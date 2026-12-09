#include "notch/notch_quick_capture.h"
#include "core/i18n.h"
#include "notch/notch_idle_glyphs.h"
#include "notch/notch_lucide_icons.h"

#include <winrt/base.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <vector>

namespace gili {

namespace {

std::wstring utf8_to_wide_qc(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return {};
    std::wstring out(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), out.data(), n);
    return out;
}

bool pt_in_rect_qc(const D2D1_RECT_F& rc, float x, float y) {
    return x >= rc.left && x <= rc.right && y >= rc.top && y <= rc.bottom;
}

D2D1_COLOR_F rgba_u32(uint32_t hex, float a) {
    return D2D1::ColorF(
        static_cast<float>((hex >> 16) & 0xFF) / 255.0f,
        static_cast<float>((hex >> 8) & 0xFF) / 255.0f,
        static_cast<float>(hex & 0xFF) / 255.0f,
        a
    );
}

void fill_rr_qc(ID2D1DeviceContext* dc, const D2D1_RECT_F& rc, float r, D2D1_COLOR_F col) {
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (SUCCEEDED(dc->CreateSolidColorBrush(col, br.put())) && br) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(rc, r, r), br.get());
    }
}

void stroke_rr_qc(ID2D1DeviceContext* dc, const D2D1_RECT_F& rc, float r, D2D1_COLOR_F col, float w = 1.0f) {
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (SUCCEEDED(dc->CreateSolidColorBrush(col, br.put())) && br) {
        dc->DrawRoundedRectangle(D2D1::RoundedRect(rc, r, r), br.get(), w);
    }
}

void draw_text_qc(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const std::string& utf8,
    const D2D1_RECT_F& rc,
    float size,
    DWRITE_FONT_WEIGHT weight,
    D2D1_COLOR_F col,
    DWRITE_TEXT_ALIGNMENT align = DWRITE_TEXT_ALIGNMENT_LEADING,
    bool wrap = false,
    const wchar_t* font_family = L"Segoe UI"
) {
    if (!dwrite || utf8.empty()) return;
    std::wstring ws = utf8_to_wide_qc(utf8);
    if (ws.empty()) return;
    winrt::com_ptr<IDWriteTextFormat> fmt;
    if (FAILED(dwrite->CreateTextFormat(
        font_family, nullptr, weight, DWRITE_FONT_STYLE_NORMAL,
        DWRITE_FONT_STRETCH_NORMAL, size, L"en-us", fmt.put()))) return;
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
    if (SUCCEEDED(dc->CreateSolidColorBrush(col, br.put())) && br) {
        dc->DrawText(ws.c_str(), static_cast<UINT32>(ws.size()), fmt.get(), rc, br.get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
    }
}

void draw_text_with_caret_qc(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const std::string& utf8,
    const D2D1_RECT_F& rc,
    float size,
    DWRITE_FONT_WEIGHT weight,
    D2D1_COLOR_F text_col,
    D2D1_COLOR_F caret_col,
    bool show_caret,
    bool wrap,
    bool has_hl = false,
    size_t hl_byte_start = 0,
    size_t hl_byte_end = 0,
    D2D1_COLOR_F hl_bg = D2D1::ColorF(0, 0, 0, 0),
    D2D1_COLOR_F hl_underline = D2D1::ColorF(0, 0, 0, 0)
) {
    if (!dwrite) return;
    float w = std::max(8.0f, rc.right - rc.left);
    float h = std::max(16.0f, rc.bottom - rc.top);
    std::wstring ws = utf8_to_wide_qc(utf8);

    winrt::com_ptr<IDWriteTextFormat> fmt;
    if (FAILED(dwrite->CreateTextFormat(
        L"Segoe UI", nullptr, weight, DWRITE_FONT_STYLE_NORMAL,
        DWRITE_FONT_STRETCH_NORMAL, size, L"en-us", fmt.put()))) return;
    fmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
    fmt->SetParagraphAlignment(wrap ? DWRITE_PARAGRAPH_ALIGNMENT_NEAR : DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    fmt->SetWordWrapping(wrap ? DWRITE_WORD_WRAPPING_WRAP : DWRITE_WORD_WRAPPING_NO_WRAP);

    // Use unbounded layout width for single-line auto-scroll, or unbounded height for multiline auto-scroll
    float layout_w = wrap ? w : 4096.0f;
    float layout_h = wrap ? 4096.0f : h;

    winrt::com_ptr<IDWriteTextLayout> layout;
    if (FAILED(dwrite->CreateTextLayout(
        ws.c_str(), static_cast<UINT32>(ws.size()), fmt.get(), layout_w, layout_h, layout.put())) || !layout) {
        return;
    }

    float px = 0.0f;
    float py = 0.0f;
    DWRITE_HIT_TEST_METRICS htm{};
    layout->HitTestTextPosition(static_cast<UINT32>(ws.size()), FALSE, &px, &py, &htm);
    float caret_h = std::max(14.0f, htm.height > 2.0f ? htm.height : (size * 1.25f));

    float scroll_x = 0.0f;
    float scroll_y = 0.0f;
    if (!wrap && px + 6.0f > w) {
        scroll_x = (px + 6.0f) - w;
    }
    if (wrap && py + caret_h + 2.0f > h) {
        scroll_y = (py + caret_h + 2.0f) - h;
    }

    dc->PushAxisAlignedClip(rc, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

    // Optional inline NLP syntax highlight backdrop (1:1 QuickTodoNotchCard.tsx)
    if (has_hl && hl_byte_end > hl_byte_start && hl_byte_end <= utf8.size()) {
        std::wstring pre_w = utf8_to_wide_qc(utf8.substr(0, hl_byte_start));
        std::wstring mid_w = utf8_to_wide_qc(utf8.substr(hl_byte_start, hl_byte_end - hl_byte_start));
        if (!mid_w.empty()) {
            UINT32 actual = 0;
            layout->HitTestTextRange(
                static_cast<UINT32>(pre_w.size()), static_cast<UINT32>(mid_w.size()),
                0.0f, 0.0f, nullptr, 0, &actual
            );
            if (actual > 0 && actual <= 8) {
                std::vector<DWRITE_HIT_TEST_METRICS> hms(actual);
                if (SUCCEEDED(layout->HitTestTextRange(
                    static_cast<UINT32>(pre_w.size()), static_cast<UINT32>(mid_w.size()),
                    0.0f, 0.0f, hms.data(), actual, &actual))) {
                    for (UINT32 i = 0; i < actual; ++i) {
                        const auto& m = hms[i];
                        D2D1_RECT_F hrc = D2D1::RectF(
                            rc.left + m.left - scroll_x - 3.0f,
                            rc.top + m.top - scroll_y - 1.0f,
                            rc.left + m.left + m.width - scroll_x + 3.0f,
                            rc.top + m.top + m.height - scroll_y + 1.0f
                        );
                        fill_rr_qc(dc, hrc, 5.0f, hl_bg);
                        fill_rr_qc(dc, D2D1::RectF(hrc.left + 2.0f, hrc.bottom - 2.0f, hrc.right - 2.0f, hrc.bottom), 1.0f, hl_underline);
                    }
                }
            }
        }
    }

    if (!ws.empty()) {
        winrt::com_ptr<ID2D1SolidColorBrush> br;
        if (SUCCEEDED(dc->CreateSolidColorBrush(text_col, br.put())) && br) {
            dc->DrawTextLayout(D2D1::Point2F(rc.left - scroll_x, rc.top - scroll_y), layout.get(), br.get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
        }
    }

    if (show_caret) {
        float caret_x = std::clamp(rc.left + px - scroll_x + 1.0f, rc.left + 1.0f, rc.right - 2.0f);
        float caret_y = wrap
            ? std::clamp(rc.top + py - scroll_y + 1.0f, rc.top, rc.bottom - caret_h)
            : ((rc.top + rc.bottom - caret_h) * 0.5f);
        D2D1_RECT_F crc = D2D1::RectF(caret_x, caret_y, caret_x + 1.8f, caret_y + caret_h);
        fill_rr_qc(dc, crc, 0.9f, caret_col);
    }

    dc->PopAxisAlignedClip();
}

float measure_chip_w(IDWriteFactory* dwrite, const std::string& s, float size, DWRITE_FONT_WEIGHT wt, float pad_x) {
    if (!dwrite || s.empty()) return pad_x * 2.0f + 24.0f;
    return measure_dwrite_text_width(dwrite, utf8_to_wide_qc(s), L"Segoe UI", size, wt) + pad_x * 2.0f;
}

std::vector<const NotchTodoItem*> collect_upcoming_todos(const NotchTodoState& todos) {
    std::vector<const NotchTodoItem*> out;
    for (const auto& t : todos.items) {
        if (!t.completed) out.push_back(&t);
    }
    std::stable_sort(out.begin(), out.end(), [](const NotchTodoItem* a, const NotchTodoItem* b) {
        bool ha = a->due_at_ms > 0;
        bool hb = b->due_at_ms > 0;
        if (ha && hb) return a->due_at_ms < b->due_at_ms;
        if (ha) return true;
        if (hb) return false;
        return a->id > b->id;
    });
    if (out.size() > 3) out.resize(3);
    return out;
}

std::vector<const NotchNoteItem*> collect_recent_notes(const NotchNotesState& notes) {
    std::vector<const NotchNoteItem*> out;
    for (const auto& n : notes.notes) {
        out.push_back(&n);
        if (out.size() >= 3) break;
    }
    return out;
}

D2D1_COLOR_F note_dot_color(int color_idx, bool is_light, float alpha) {
    static constexpr uint32_t kDarkDots[4] = { 0x60A5FA, 0x34D399, 0xFBBF24, 0xFB7185 };
    static constexpr uint32_t kLightDots[4] = { 0x2563EB, 0x059669, 0xD97706, 0xE11D48 };
    int idx = std::clamp(color_idx, 0, 3);
    return rgba_u32(is_light ? kLightDots[idx] : kDarkDots[idx], alpha);
}

struct QuickTodoLayout {
    D2D1_RECT_F input_box{};
    D2D1_RECT_F chip_due{};
    D2D1_RECT_F chip_set_time{};
    D2D1_RECT_F chip_remind{};
    D2D1_RECT_F preset_today{};
    D2D1_RECT_F preset_tomorrow{};
    D2D1_RECT_F preset_weekend{};
    D2D1_RECT_F picker_day_prev{};
    D2D1_RECT_F picker_day_box{};
    D2D1_RECT_F picker_day_next{};
    D2D1_RECT_F picker_time_prev{};
    D2D1_RECT_F picker_time_box{};
    D2D1_RECT_F picker_time_next{};
    std::array<D2D1_RECT_F, 5> repeat_chips{};
    D2D1_RECT_F btn_cancel{};
    D2D1_RECT_F btn_save{};
    D2D1_RECT_F btn_undo{};
    D2D1_RECT_F btn_open_full{};
    std::array<D2D1_RECT_F, 3> saved_rows{};
    int saved_row_count = 0;
    std::array<int, 3> saved_row_ids{ -1, -1, -1 };
};

QuickTodoLayout compute_quick_todo_layout(
    const D2D1_RECT_F& body,
    const NotchQuickCaptureState& st,
    const NotchTodoState& todos,
    IDWriteFactory* dwrite
) {
    QuickTodoLayout l{};
    const float pad_x = 22.0f;
    const float pad_t = 16.0f;
    const float pad_b = 14.0f;
    const float left = body.left + pad_x;
    const float right = body.right - pad_x;

    if (!st.saved) {
        const float input_top = body.top + pad_t + 34.0f;
        l.input_box = D2D1::RectF(left, input_top, right, input_top + 40.0f);

        const float chips_y = l.input_box.bottom + 10.0f;
        const float chip_h = 28.0f;
        float x = left;

        std::string set_time_lbl = tr("Atur waktu", "Set time");
        float stw = measure_chip_w(dwrite, set_time_lbl, 11.5f, DWRITE_FONT_WEIGHT_MEDIUM, 10.0f) + 18.0f;

        if (st.has_effective_due()) {
            std::string chip_lbl = st.effective_chip_label();
            float dw = std::min(198.0f, measure_chip_w(dwrite, chip_lbl, 11.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, 10.0f) + 32.0f);
            l.chip_due = D2D1::RectF(x, chips_y, x + dw, chips_y + chip_h);
            x = l.chip_due.right + 7.0f;

            l.chip_set_time = D2D1::RectF(x, chips_y, x + stw, chips_y + chip_h);

            std::string rem_lbl = tr("Ingatkan 10m", "Remind 10m");
            float rw = measure_chip_w(dwrite, rem_lbl, 11.5f, DWRITE_FONT_WEIGHT_MEDIUM, 10.0f) + 18.0f;
            l.chip_remind = D2D1::RectF(right - rw, chips_y, right, chips_y + chip_h);

            float next_y = chips_y + chip_h + 8.0f;
            if (st.custom_picker_open) {
                const float ph = 26.0f;
                float px = left;
                l.picker_day_prev = D2D1::RectF(px, next_y, px + 26.0f, next_y + ph);
                px = l.picker_day_prev.right + 4.0f;
                l.picker_day_box = D2D1::RectF(px, next_y, px + 148.0f, next_y + ph);
                px = l.picker_day_box.right + 4.0f;
                l.picker_day_next = D2D1::RectF(px, next_y, px + 26.0f, next_y + ph);

                px = l.picker_day_next.right + 14.0f;
                l.picker_time_prev = D2D1::RectF(px, next_y, px + 26.0f, next_y + ph);
                px = l.picker_time_prev.right + 4.0f;
                l.picker_time_box = D2D1::RectF(px, next_y, px + 76.0f, next_y + ph);
                px = l.picker_time_box.right + 4.0f;
                l.picker_time_next = D2D1::RectF(px, next_y, px + 26.0f, next_y + ph);
                next_y += ph + 8.0f;
            }

            const float rep_h = 24.0f;
            float rx = left;
            const char* kRepLabelsId[5] = { "Sekali", "Harian", "Hari Kerja", "Mingguan", "Bulanan" };
            const char* kRepLabelsEn[5] = { "Once", "Daily", "Weekdays", "Weekly", "Monthly" };
            for (int i = 0; i < 5; ++i) {
                std::string rl = is_id_ui() ? kRepLabelsId[i] : kRepLabelsEn[i];
                float w = measure_chip_w(dwrite, rl, 11.0f, DWRITE_FONT_WEIGHT_MEDIUM, 9.0f) + (i == 0 ? 14.0f : 0.0f);
                l.repeat_chips[static_cast<size_t>(i)] = D2D1::RectF(rx, next_y, rx + w, next_y + rep_h);
                rx += w + 6.0f;
            }
        } else {
            std::string t0 = tr("Hari ini", "Today");
            std::string t1 = tr("Besok", "Tomorrow");
            std::string t2 = tr("Akhir pekan", "Weekend");
            float w0 = measure_chip_w(dwrite, t0, 11.5f, DWRITE_FONT_WEIGHT_MEDIUM, 12.0f);
            float w1 = measure_chip_w(dwrite, t1, 11.5f, DWRITE_FONT_WEIGHT_MEDIUM, 12.0f);
            float w2 = measure_chip_w(dwrite, t2, 11.5f, DWRITE_FONT_WEIGHT_MEDIUM, 12.0f);
            l.preset_today = D2D1::RectF(x, chips_y, x + w0, chips_y + chip_h);
            x = l.preset_today.right + 7.0f;
            l.preset_tomorrow = D2D1::RectF(x, chips_y, x + w1, chips_y + chip_h);
            x = l.preset_tomorrow.right + 7.0f;
            l.preset_weekend = D2D1::RectF(x, chips_y, x + w2, chips_y + chip_h);
            x = l.preset_weekend.right + 7.0f;
            l.chip_set_time = D2D1::RectF(x, chips_y, x + stw, chips_y + chip_h);
        }

        const float bot_h = 30.0f;
        const float bot_top = body.bottom - pad_b - bot_h;
        std::string save_lbl = tr("Simpan", "Save");
        float save_w = std::max(84.0f, measure_chip_w(dwrite, save_lbl, 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, 14.0f) + 14.0f);
        l.btn_save = D2D1::RectF(right - save_w, bot_top, right, bot_top + bot_h);

        std::string cancel_lbl = tr("Batal", "Cancel");
        float cancel_w = std::max(60.0f, measure_chip_w(dwrite, cancel_lbl, 12.0f, DWRITE_FONT_WEIGHT_MEDIUM, 12.0f));
        l.btn_cancel = D2D1::RectF(l.btn_save.left - 8.0f - cancel_w, bot_top, l.btn_save.left - 8.0f, bot_top + bot_h);
    } else {
        const float head_y = body.top + pad_t;
        std::string undo_lbl = tr("Urungkan", "Undo");
        float undo_w = std::max(74.0f, measure_chip_w(dwrite, undo_lbl, 11.5f, DWRITE_FONT_WEIGHT_MEDIUM, 11.0f) + 14.0f);
        l.btn_undo = D2D1::RectF(right - undo_w, head_y + 4.0f, right, head_y + 32.0f);

        auto upcoming = collect_upcoming_todos(todos);
        l.saved_row_count = static_cast<int>(upcoming.size());
        float row_y = body.top + pad_t + 82.0f;
        const float row_h = 38.0f;
        for (int i = 0; i < l.saved_row_count && i < 3; ++i) {
            l.saved_rows[static_cast<size_t>(i)] = D2D1::RectF(left, row_y, right, row_y + row_h);
            l.saved_row_ids[static_cast<size_t>(i)] = upcoming[static_cast<size_t>(i)]->id;
            row_y += row_h + 6.0f;
        }

        const float bot_h = 28.0f;
        const float bot_top = body.bottom - pad_b - bot_h;
        std::string open_lbl = tr("Buka daftar lengkap", "Open full list");
        float open_w = measure_chip_w(dwrite, open_lbl, 11.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, 10.0f) + 14.0f;
        l.btn_open_full = D2D1::RectF(right - open_w, bot_top, right, bot_top + bot_h);
    }

    return l;
}

struct QuickNoteLayout {
    D2D1_RECT_F input_box{};
    std::array<D2D1_RECT_F, 4> color_dots{};
    D2D1_RECT_F pin_toggle{};
    D2D1_RECT_F btn_cancel{};
    D2D1_RECT_F btn_save{};
    D2D1_RECT_F btn_undo{};
    D2D1_RECT_F btn_open_full{};
    std::array<D2D1_RECT_F, 3> saved_rows{};
    int saved_row_count = 0;
    std::array<int, 3> saved_row_ids{ -1, -1, -1 };
};

QuickNoteLayout compute_quick_note_layout(
    const D2D1_RECT_F& body,
    const NotchQuickCaptureState& st,
    const NotchNotesState& notes,
    IDWriteFactory* dwrite
) {
    QuickNoteLayout l{};
    const float pad_x = 22.0f;
    const float pad_t = 16.0f;
    const float pad_b = 14.0f;
    const float left = body.left + pad_x;
    const float right = body.right - pad_x;

    if (!st.saved) {
        const float input_top = body.top + pad_t + 32.0f;
        const float bot_h = 30.0f;
        const float bot_top = body.bottom - pad_b - bot_h;
        l.input_box = D2D1::RectF(left, input_top, right, bot_top - 10.0f);

        float cx = left;
        const float dot_cy = bot_top + bot_h * 0.5f;
        for (int i = 0; i < 4; ++i) {
            l.color_dots[static_cast<size_t>(i)] = D2D1::RectF(cx, dot_cy - 11.0f, cx + 22.0f, dot_cy + 11.0f);
            cx += 26.0f;
        }

        cx += 6.0f;
        std::string pin_lbl = st.note_pinned ? tr("Disematkan", "Pinned") : tr("Sematkan", "Pin");
        float pin_w = measure_chip_w(dwrite, pin_lbl, 11.5f, DWRITE_FONT_WEIGHT_MEDIUM, 10.0f) + 16.0f;
        l.pin_toggle = D2D1::RectF(cx, bot_top + 1.0f, cx + pin_w, bot_top + bot_h - 1.0f);

        std::string save_lbl = tr("Simpan", "Save");
        float save_w = std::max(84.0f, measure_chip_w(dwrite, save_lbl, 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, 14.0f) + 14.0f);
        l.btn_save = D2D1::RectF(right - save_w, bot_top, right, bot_top + bot_h);

        std::string cancel_lbl = tr("Batal", "Cancel");
        float cancel_w = std::max(60.0f, measure_chip_w(dwrite, cancel_lbl, 12.0f, DWRITE_FONT_WEIGHT_MEDIUM, 12.0f));
        l.btn_cancel = D2D1::RectF(l.btn_save.left - 8.0f - cancel_w, bot_top, l.btn_save.left - 8.0f, bot_top + bot_h);
    } else {
        const float head_y = body.top + pad_t;
        std::string undo_lbl = tr("Urungkan", "Undo");
        float undo_w = std::max(74.0f, measure_chip_w(dwrite, undo_lbl, 11.5f, DWRITE_FONT_WEIGHT_MEDIUM, 11.0f) + 14.0f);
        l.btn_undo = D2D1::RectF(right - undo_w, head_y + 4.0f, right, head_y + 32.0f);

        auto recent = collect_recent_notes(notes);
        l.saved_row_count = static_cast<int>(recent.size());
        float row_y = body.top + pad_t + 80.0f;
        const float row_h = 40.0f;
        for (int i = 0; i < l.saved_row_count && i < 3; ++i) {
            l.saved_rows[static_cast<size_t>(i)] = D2D1::RectF(left, row_y, right, row_y + row_h);
            l.saved_row_ids[static_cast<size_t>(i)] = recent[static_cast<size_t>(i)]->id;
            row_y += row_h + 6.0f;
        }

        const float bot_h = 28.0f;
        const float bot_top = body.bottom - pad_b - bot_h;
        std::string open_lbl = tr("Buka catatan", "Open notes");
        float open_w = measure_chip_w(dwrite, open_lbl, 11.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, 10.0f) + 14.0f;
        l.btn_open_full = D2D1::RectF(right - open_w, bot_top, right, bot_top + bot_h);
    }

    return l;
}

void draw_quick_todo_card(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& body,
    const NotchQuickCaptureState& st,
    const NotchQuickCaptureInteraction& inter,
    const NotchTodoState& todos,
    bool is_light,
    float alpha
) {
    QuickTodoLayout l = compute_quick_todo_layout(body, st, todos, dwrite);
    const float pad_x = 22.0f;
    const float pad_t = 16.0f;
    const float left = body.left + pad_x;
    const float right = body.right - pad_x;

    // WCAG AA verified palette
    D2D1_COLOR_F text_main = is_light ? rgba_u32(0x0F172A, alpha) : rgba_u32(0xF8FAFC, alpha);
    D2D1_COLOR_F text_sub = is_light ? rgba_u32(0x475467, alpha) : rgba_u32(0xA1A1AA, alpha);
    D2D1_COLOR_F chip_bg = is_light ? D2D1::ColorF(0, 0, 0, 0.055f * alpha) : D2D1::ColorF(1, 1, 1, 0.075f * alpha);
    D2D1_COLOR_F chip_hover = is_light ? D2D1::ColorF(0, 0, 0, 0.10f * alpha) : D2D1::ColorF(1, 1, 1, 0.13f * alpha);
    D2D1_COLOR_F accent_bg = is_light ? rgba_u32(0xE4EEFE, alpha) : rgba_u32(0x132033, alpha);
    D2D1_COLOR_F accent_fg = is_light ? rgba_u32(0x1D4ED8, alpha) : rgba_u32(0x93C5FD, alpha);
    D2D1_COLOR_F accent_brd = is_light ? rgba_u32(0x3B82F6, 0.45f * alpha) : rgba_u32(0x60A5FA, 0.45f * alpha);
    D2D1_COLOR_F primary_bg = is_light ? rgba_u32(0x0F172A, alpha) : rgba_u32(0xF8FAFC, alpha);
    D2D1_COLOR_F primary_fg = is_light ? rgba_u32(0xF8FAFC, alpha) : rgba_u32(0x0B0C10, alpha);
    D2D1_COLOR_F success_fg = is_light ? rgba_u32(0x047857, alpha) : rgba_u32(0x4ADE80, alpha);
    D2D1_COLOR_F divider_col = is_light ? D2D1::ColorF(0, 0, 0, 0.09f * alpha) : D2D1::ColorF(1, 1, 1, 0.09f * alpha);

    if (!st.saved) {
        // Header row: icon badge + title + shortcut chip
        D2D1_RECT_F badge_rc = D2D1::RectF(left, body.top + pad_t, left + 26.0f, body.top + pad_t + 26.0f);
        fill_rr_qc(dc, badge_rc, 8.0f, accent_bg);
        draw_lucide_icon(dc, LucideIcon::ListTodo, left + 13.0f, body.top + pad_t + 13.0f, 14.0f, accent_fg, 2.0f);

        draw_text_qc(
            dc, dwrite, tr("Tugas Cepat", "Quick To-Do"),
            D2D1::RectF(left + 35.0f, body.top + pad_t, right - 120.0f, body.top + pad_t + 26.0f),
            12.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, text_sub
        );

        std::string sc = st.shortcut_label.empty() ? "CTRL ALT T" : st.shortcut_label;
        float sc_w = measure_dwrite_text_width(dwrite, utf8_to_wide_qc(sc), L"Consolas", 10.5f, DWRITE_FONT_WEIGHT_MEDIUM) + 14.0f;
        D2D1_RECT_F sc_rc = D2D1::RectF(right - sc_w, body.top + pad_t + 3.0f, right, body.top + pad_t + 23.0f);
        stroke_rr_qc(dc, sc_rc, 6.0f, divider_col, 1.0f);
        draw_text_qc(dc, dwrite, sc, sc_rc, 10.0f, DWRITE_FONT_WEIGHT_MEDIUM, text_sub, DWRITE_TEXT_ALIGNMENT_CENTER, false, L"Consolas");

        // Input box
        D2D1_COLOR_F inp_bg = is_light ? D2D1::ColorF(0, 0, 0, 0.04f * alpha) : D2D1::ColorF(1, 1, 1, 0.055f * alpha);
        fill_rr_qc(dc, l.input_box, 10.0f, inp_bg);
        stroke_rr_qc(dc, l.input_box, 10.0f, accent_brd, 1.2f);

        D2D1_RECT_F inp_inner = D2D1::RectF(l.input_box.left + 12.0f, l.input_box.top + 2.0f, l.input_box.right - 12.0f, l.input_box.bottom - 2.0f);
        if (st.input_text.empty()) {
            draw_text_qc(
                dc, dwrite,
                tr("Ketik tugas... mis. Meeting besok 14:00", "Type a task... e.g. Standup tomorrow 10:00"),
                inp_inner, 14.5f, DWRITE_FONT_WEIGHT_MEDIUM,
                is_light ? rgba_u32(0x667085, 0.85f * alpha) : rgba_u32(0x8B8B95, 0.90f * alpha)
            );
            draw_text_with_caret_qc(dc, dwrite, "", inp_inner, 15.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, text_main, accent_fg, st.caret_visible, false);
        } else {
            bool show_nlp_hl = (st.manual_preset < 0 && st.nlp.has_date && st.nlp.end_idx > st.nlp.start_idx);
            D2D1_COLOR_F hl_bg = is_light ? rgba_u32(0x3B82F6, 0.16f * alpha) : rgba_u32(0x3B82F6, 0.24f * alpha);
            D2D1_COLOR_F hl_ul = is_light ? rgba_u32(0x2563EB, 0.85f * alpha) : rgba_u32(0x60A5FA, 0.90f * alpha);
            draw_text_with_caret_qc(
                dc, dwrite, st.input_text, inp_inner, 15.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                text_main, accent_fg, st.caret_visible, false,
                show_nlp_hl, st.nlp.start_idx, st.nlp.end_idx, hl_bg, hl_ul
            );
        }

        // Chips row
        auto draw_set_time_chip = [&]() {
            bool h_st = (inter.hovered == NotchQuickCaptureHitZone::TodoSetTimeBtn);
            bool active = st.custom_picker_open;
            fill_rr_qc(dc, l.chip_set_time, 14.0f, active ? accent_bg : (h_st ? chip_hover : chip_bg));
            if (active) stroke_rr_qc(dc, l.chip_set_time, 14.0f, accent_brd, 1.0f);
            float scy = (l.chip_set_time.top + l.chip_set_time.bottom) * 0.5f;
            D2D1_COLOR_F sfg = active ? accent_fg : text_main;
            draw_lucide_icon(dc, LucideIcon::Calendar, l.chip_set_time.left + 13.0f, scy, 12.0f, sfg, 2.0f);
            draw_text_qc(
                dc, dwrite, tr("Atur waktu", "Set time"),
                D2D1::RectF(l.chip_set_time.left + 23.0f, l.chip_set_time.top, l.chip_set_time.right - 8.0f, l.chip_set_time.bottom),
                11.5f, DWRITE_FONT_WEIGHT_MEDIUM, sfg
            );
        };

        if (st.has_effective_due()) {
            bool h_due = (inter.hovered == NotchQuickCaptureHitZone::TodoDateChipClear);
            fill_rr_qc(dc, l.chip_due, 14.0f, h_due ? rgba_u32(0x2563EB, 0.24f * alpha) : accent_bg);
            stroke_rr_qc(dc, l.chip_due, 14.0f, accent_brd, 1.0f);
            float cy = (l.chip_due.top + l.chip_due.bottom) * 0.5f;
            draw_lucide_icon(dc, LucideIcon::Clock, l.chip_due.left + 14.0f, cy, 12.5f, accent_fg, 2.0f);
            draw_text_qc(
                dc, dwrite, st.effective_chip_label(),
                D2D1::RectF(l.chip_due.left + 25.0f, l.chip_due.top, l.chip_due.right - 22.0f, l.chip_due.bottom),
                11.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, accent_fg
            );
            draw_lucide_icon(dc, LucideIcon::X, l.chip_due.right - 12.0f, cy, 10.5f, accent_fg, 2.1f);

            draw_set_time_chip();

            bool h_rem = (inter.hovered == NotchQuickCaptureHitZone::TodoRemindToggle);
            D2D1_COLOR_F rbg = st.remind_10m ? accent_bg : (h_rem ? chip_hover : chip_bg);
            D2D1_COLOR_F rfg = st.remind_10m ? accent_fg : text_sub;
            fill_rr_qc(dc, l.chip_remind, 14.0f, rbg);
            if (st.remind_10m) stroke_rr_qc(dc, l.chip_remind, 14.0f, accent_brd, 1.0f);
            draw_lucide_icon(
                dc, st.remind_10m ? LucideIcon::Bell : LucideIcon::BellOff,
                l.chip_remind.left + 13.0f, cy, 12.0f, rfg, 2.0f
            );
            draw_text_qc(
                dc, dwrite, tr("Ingatkan 10m", "Remind 10m"),
                D2D1::RectF(l.chip_remind.left + 23.0f, l.chip_remind.top, l.chip_remind.right - 8.0f, l.chip_remind.bottom),
                11.5f, DWRITE_FONT_WEIGHT_MEDIUM, rfg
            );

            if (st.custom_picker_open) {
                auto draw_step_btn = [&](const D2D1_RECT_F& rc, LucideIcon ic, NotchQuickCaptureHitZone hz) {
                    bool hov = (inter.hovered == hz);
                    fill_rr_qc(dc, rc, 8.0f, hov ? chip_hover : chip_bg);
                    draw_lucide_icon(dc, ic, (rc.left + rc.right) * 0.5f, (rc.top + rc.bottom) * 0.5f, 12.0f, text_main, 2.1f);
                };
                draw_step_btn(l.picker_day_prev, LucideIcon::ChevronLeft, NotchQuickCaptureHitZone::TodoPickerDayPrev);
                fill_rr_qc(dc, l.picker_day_box, 8.0f, chip_bg);
                draw_text_qc(dc, dwrite, st.custom_day_label.empty() ? tr("Hari ini", "Today") : st.custom_day_label, l.picker_day_box, 11.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, text_main, DWRITE_TEXT_ALIGNMENT_CENTER);
                draw_step_btn(l.picker_day_next, LucideIcon::ChevronRight, NotchQuickCaptureHitZone::TodoPickerDayNext);

                draw_step_btn(l.picker_time_prev, LucideIcon::ChevronLeft, NotchQuickCaptureHitZone::TodoPickerTimePrev);
                fill_rr_qc(dc, l.picker_time_box, 8.0f, chip_bg);
                char tbuf[16]{};
                std::snprintf(tbuf, sizeof(tbuf), "%02d:%02d", std::clamp(st.custom_hour, 0, 23), std::clamp(st.custom_minute, 0, 59));
                draw_text_qc(dc, dwrite, tbuf, l.picker_time_box, 11.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, accent_fg, DWRITE_TEXT_ALIGNMENT_CENTER, false, L"Consolas");
                draw_step_btn(l.picker_time_next, LucideIcon::ChevronRight, NotchQuickCaptureHitZone::TodoPickerTimeNext);
            }

            // Repeat row (all 5 rules 1:1 with main)
            const char* kRepLabelsId[5] = { "Sekali", "Harian", "Hari Kerja", "Mingguan", "Bulanan" };
            const char* kRepLabelsEn[5] = { "Once", "Daily", "Weekdays", "Weekly", "Monthly" };
            for (int i = 0; i < 5; ++i) {
                const D2D1_RECT_F& rrc = l.repeat_chips[static_cast<size_t>(i)];
                bool active = (st.repeat_idx == i);
                bool hov = (inter.hovered == NotchQuickCaptureHitZone::TodoRepeatChip && inter.hovered_id == i);
                fill_rr_qc(dc, rrc, 12.0f, active ? accent_bg : (hov ? chip_hover : chip_bg));
                if (active) stroke_rr_qc(dc, rrc, 12.0f, accent_brd, 1.0f);
                float rcy = (rrc.top + rrc.bottom) * 0.5f;
                float tx_l = rrc.left;
                if (i == 0) {
                    draw_lucide_icon(dc, LucideIcon::Repeat, rrc.left + 12.0f, rcy, 10.5f, active ? accent_fg : text_sub, 2.0f);
                    tx_l += 12.0f;
                }
                draw_text_qc(
                    dc, dwrite, is_id_ui() ? kRepLabelsId[i] : kRepLabelsEn[i],
                    D2D1::RectF(tx_l, rrc.top, rrc.right, rrc.bottom),
                    11.0f, active ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_MEDIUM,
                    active ? accent_fg : text_sub, DWRITE_TEXT_ALIGNMENT_CENTER
                );
            }
        } else {
            auto draw_preset = [&](const D2D1_RECT_F& rc, const std::string& lbl, NotchQuickCaptureHitZone hz) {
                bool hov = (inter.hovered == hz);
                fill_rr_qc(dc, rc, 14.0f, hov ? chip_hover : chip_bg);
                draw_text_qc(dc, dwrite, lbl, rc, 11.5f, DWRITE_FONT_WEIGHT_MEDIUM, text_main, DWRITE_TEXT_ALIGNMENT_CENTER);
            };
            draw_preset(l.preset_today, tr("Hari ini", "Today"), NotchQuickCaptureHitZone::TodoPresetToday);
            draw_preset(l.preset_tomorrow, tr("Besok", "Tomorrow"), NotchQuickCaptureHitZone::TodoPresetTomorrow);
            draw_preset(l.preset_weekend, tr("Akhir pekan", "Weekend"), NotchQuickCaptureHitZone::TodoPresetWeekend);
            draw_set_time_chip();
        }

        // Bottom hint & action buttons
        std::string hint = st.nlp.has_date
            ? tr("Tanggal terdeteksi otomatis", "Date detected automatically")
            : tr("Tekan Enter untuk simpan · Esc batal", "Press Enter to save · Esc cancel");
        draw_text_qc(
            dc, dwrite, hint,
            D2D1::RectF(left, l.btn_save.top, l.btn_cancel.left - 10.0f, l.btn_save.bottom),
            11.0f, DWRITE_FONT_WEIGHT_NORMAL, text_sub
        );

        bool h_can = (inter.hovered == NotchQuickCaptureHitZone::CancelBtn);
        if (h_can) fill_rr_qc(dc, l.btn_cancel, 9.0f, chip_hover);
        draw_text_qc(dc, dwrite, tr("Batal", "Cancel"), l.btn_cancel, 12.0f, DWRITE_FONT_WEIGHT_MEDIUM, text_sub, DWRITE_TEXT_ALIGNMENT_CENTER);

        bool can_save = !st.input_text.empty() && st.input_text.find_first_not_of(" \t\r\n") != std::string::npos;
        bool h_save = (inter.hovered == NotchQuickCaptureHitZone::SaveBtn);
        D2D1_COLOR_F sbg = can_save ? primary_bg : chip_bg;
        if (can_save && h_save) sbg.a *= 0.88f;
        D2D1_COLOR_F sfg = can_save ? primary_fg : text_sub;
        fill_rr_qc(dc, l.btn_save, 15.0f, sbg);
        draw_text_qc(
            dc, dwrite, tr("Simpan", "Save"),
            D2D1::RectF(l.btn_save.left + 8.0f, l.btn_save.top, l.btn_save.right - 22.0f, l.btn_save.bottom),
            12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, sfg, DWRITE_TEXT_ALIGNMENT_CENTER
        );
        draw_lucide_icon(dc, LucideIcon::CornerDownLeft, l.btn_save.right - 14.0f, (l.btn_save.top + l.btn_save.bottom) * 0.5f, 11.5f, sfg, 2.1f);
        return;
    }

    // === SAVED CONFIRMATION STATE ===
    D2D1_RECT_F ok_badge = D2D1::RectF(left, body.top + pad_t + 2.0f, left + 30.0f, body.top + pad_t + 32.0f);
    fill_rr_qc(dc, ok_badge, 15.0f, is_light ? rgba_u32(0x047857, 0.14f * alpha) : rgba_u32(0x4ADE80, 0.16f * alpha));
    draw_lucide_icon(dc, LucideIcon::Check, left + 15.0f, body.top + pad_t + 17.0f, 15.0f, success_fg, 2.3f);

    draw_text_qc(
        dc, dwrite, tr("Tugas ditambahkan", "Task added"),
        D2D1::RectF(left + 40.0f, body.top + pad_t, l.btn_undo.left - 10.0f, body.top + pad_t + 16.0f),
        11.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, success_fg
    );
    draw_text_qc(
        dc, dwrite, st.saved_title,
        D2D1::RectF(left + 40.0f, body.top + pad_t + 16.0f, l.btn_undo.left - 10.0f, body.top + pad_t + 36.0f),
        13.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, text_main
    );

    bool h_undo = (inter.hovered == NotchQuickCaptureHitZone::UndoBtn);
    fill_rr_qc(dc, l.btn_undo, 14.0f, h_undo ? chip_hover : chip_bg);
    draw_lucide_icon(dc, LucideIcon::RotateCcw, l.btn_undo.left + 13.0f, (l.btn_undo.top + l.btn_undo.bottom) * 0.5f, 11.5f, text_main, 2.0f);
    draw_text_qc(
        dc, dwrite, tr("Urungkan", "Undo"),
        D2D1::RectF(l.btn_undo.left + 23.0f, l.btn_undo.top, l.btn_undo.right - 8.0f, l.btn_undo.bottom),
        11.5f, DWRITE_FONT_WEIGHT_MEDIUM, text_main
    );

    // Divider
    float div_y = body.top + pad_t + 48.0f;
    fill_rr_qc(dc, D2D1::RectF(left, div_y, right, div_y + 1.0f), 0.5f, divider_col);

    // Upcoming section header
    auto upcoming = collect_upcoming_todos(todos);
    int active_count = 0;
    for (const auto& t : todos.items) {
        if (!t.completed) ++active_count;
    }
    draw_text_qc(
        dc, dwrite, tr("Mendatang", "Upcoming"),
        D2D1::RectF(left, div_y + 8.0f, left + 180.0f, div_y + 26.0f),
        11.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, text_sub
    );
    char cnt_buf[32]{};
    std::snprintf(cnt_buf, sizeof(cnt_buf), is_id_ui() ? "%d aktif" : "%d active", active_count);
    draw_text_qc(
        dc, dwrite, cnt_buf,
        D2D1::RectF(right - 120.0f, div_y + 8.0f, right, div_y + 26.0f),
        11.0f, DWRITE_FONT_WEIGHT_MEDIUM, text_sub, DWRITE_TEXT_ALIGNMENT_TRAILING
    );

    if (upcoming.empty()) {
        draw_text_qc(
            dc, dwrite, tr("Belum ada tugas aktif lainnya", "No other upcoming tasks"),
            D2D1::RectF(left, div_y + 38.0f, right, div_y + 72.0f),
            12.0f, DWRITE_FONT_WEIGHT_NORMAL, text_sub, DWRITE_TEXT_ALIGNMENT_CENTER
        );
    } else {
        int clamped_sel = std::clamp(st.selected_idx, 0, std::max(0, l.saved_row_count - 1));
        for (int i = 0; i < l.saved_row_count && i < 3; ++i) {
            const NotchTodoItem* item = upcoming[static_cast<size_t>(i)];
            const D2D1_RECT_F& rrc = l.saved_rows[static_cast<size_t>(i)];
            bool sel = (clamped_sel == i);
            bool hov = (inter.hovered == NotchQuickCaptureHitZone::TodoSavedRow && inter.hovered_id == item->id);
            fill_rr_qc(dc, rrc, 10.0f, (sel || hov) ? chip_hover : chip_bg);
            if (sel) stroke_rr_qc(dc, rrc, 10.0f, accent_brd, 1.0f);

            float rcy = (rrc.top + rrc.bottom) * 0.5f;
            D2D1_RECT_F chk = D2D1::RectF(rrc.left + 12.0f, rcy - 7.5f, rrc.left + 27.0f, rcy + 7.5f);
            if (item->completed) {
                fill_rr_qc(dc, chk, 4.5f, success_fg);
                draw_lucide_icon(dc, LucideIcon::Check, rrc.left + 19.5f, rcy, 10.0f, primary_fg, 2.4f);
            } else {
                stroke_rr_qc(dc, chk, 4.5f, text_sub, 1.4f);
            }

            float right_limit = rrc.right - 10.0f;
            if (!item->due_badge.empty() || !item->due_time.empty()) {
                std::string btxt = item->due_badge;
                if (is_id_ui()) {
                    if (btxt == "Today") btxt = "Hari ini";
                    else if (btxt == "Tomorrow") btxt = "Besok";
                }
                if (!item->due_time.empty()) {
                    if (!btxt.empty()) btxt += " \xC2\xB7 ";
                    btxt += item->due_time;
                }
                float bw = measure_chip_w(dwrite, btxt, 10.5f, DWRITE_FONT_WEIGHT_MEDIUM, 8.0f);
                D2D1_RECT_F brc = D2D1::RectF(right_limit - bw, rcy - 10.0f, right_limit, rcy + 10.0f);
                fill_rr_qc(dc, brc, 8.0f, is_light ? D2D1::ColorF(0, 0, 0, 0.06f * alpha) : D2D1::ColorF(1, 1, 1, 0.08f * alpha));
                draw_text_qc(dc, dwrite, btxt, brc, 10.5f, DWRITE_FONT_WEIGHT_MEDIUM, text_sub, DWRITE_TEXT_ALIGNMENT_CENTER);
                right_limit = brc.left - 6.0f;
            }
            if (item->id == st.saved_id) {
                std::string nlbl = tr("Baru", "New");
                float nw = measure_chip_w(dwrite, nlbl, 10.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, 7.0f);
                D2D1_RECT_F nrc = D2D1::RectF(right_limit - nw, rcy - 9.5f, right_limit, rcy + 9.5f);
                fill_rr_qc(dc, nrc, 7.0f, accent_bg);
                draw_text_qc(dc, dwrite, nlbl, nrc, 10.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, accent_fg, DWRITE_TEXT_ALIGNMENT_CENTER);
                right_limit = nrc.left - 6.0f;
            }

            draw_text_qc(
                dc, dwrite, item->text,
                D2D1::RectF(rrc.left + 36.0f, rrc.top, right_limit, rrc.bottom),
                12.5f, DWRITE_FONT_WEIGHT_MEDIUM, text_main
            );
        }
    }

    // Bottom footer
    draw_text_qc(
        dc, dwrite, tr("\xE2\x86\x91\xE2\x86\x93 pilih · Spasi selesai · Esc tutup", "\xE2\x86\x91\xE2\x86\x93 select · Space done · Esc close"),
        D2D1::RectF(left, l.btn_open_full.top, l.btn_open_full.left - 8.0f, l.btn_open_full.bottom),
        10.5f, DWRITE_FONT_WEIGHT_NORMAL, text_sub
    );
    bool h_open = (inter.hovered == NotchQuickCaptureHitZone::OpenFullBtn);
    if (h_open) fill_rr_qc(dc, l.btn_open_full, 12.0f, chip_hover);
    draw_text_qc(
        dc, dwrite, tr("Buka daftar lengkap", "Open full list"),
        D2D1::RectF(l.btn_open_full.left + 6.0f, l.btn_open_full.top, l.btn_open_full.right - 16.0f, l.btn_open_full.bottom),
        11.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, accent_fg, DWRITE_TEXT_ALIGNMENT_TRAILING
    );
    draw_lucide_icon(
        dc, LucideIcon::ChevronRight,
        l.btn_open_full.right - 9.0f, (l.btn_open_full.top + l.btn_open_full.bottom) * 0.5f,
        12.0f, accent_fg, 2.2f
    );
}

void draw_quick_note_card(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& body,
    const NotchQuickCaptureState& st,
    const NotchQuickCaptureInteraction& inter,
    const NotchNotesState& notes,
    bool is_light,
    float alpha
) {
    QuickNoteLayout l = compute_quick_note_layout(body, st, notes, dwrite);
    const float pad_x = 22.0f;
    const float pad_t = 16.0f;
    const float left = body.left + pad_x;
    const float right = body.right - pad_x;

    D2D1_COLOR_F text_main = is_light ? rgba_u32(0x0F172A, alpha) : rgba_u32(0xF8FAFC, alpha);
    D2D1_COLOR_F text_sub = is_light ? rgba_u32(0x475467, alpha) : rgba_u32(0xA1A1AA, alpha);
    D2D1_COLOR_F chip_bg = is_light ? D2D1::ColorF(0, 0, 0, 0.055f * alpha) : D2D1::ColorF(1, 1, 1, 0.075f * alpha);
    D2D1_COLOR_F chip_hover = is_light ? D2D1::ColorF(0, 0, 0, 0.10f * alpha) : D2D1::ColorF(1, 1, 1, 0.13f * alpha);
    D2D1_COLOR_F amber_bg = is_light ? rgba_u32(0xB45309, 0.12f * alpha) : rgba_u32(0xFBBF24, 0.15f * alpha);
    D2D1_COLOR_F amber_fg = is_light ? rgba_u32(0xB45309, alpha) : rgba_u32(0xFBBF24, alpha);
    D2D1_COLOR_F accent_fg = is_light ? rgba_u32(0x1D4ED8, alpha) : rgba_u32(0x93C5FD, alpha);
    D2D1_COLOR_F primary_bg = is_light ? rgba_u32(0x0F172A, alpha) : rgba_u32(0xF8FAFC, alpha);
    D2D1_COLOR_F primary_fg = is_light ? rgba_u32(0xF8FAFC, alpha) : rgba_u32(0x0B0C10, alpha);
    D2D1_COLOR_F success_fg = is_light ? rgba_u32(0x047857, alpha) : rgba_u32(0x4ADE80, alpha);
    D2D1_COLOR_F divider_col = is_light ? D2D1::ColorF(0, 0, 0, 0.09f * alpha) : D2D1::ColorF(1, 1, 1, 0.09f * alpha);

    D2D1_COLOR_F sel_dot = note_dot_color(st.note_color_idx, is_light, alpha);

    if (!st.saved) {
        D2D1_RECT_F badge_rc = D2D1::RectF(left, body.top + pad_t, left + 26.0f, body.top + pad_t + 26.0f);
        fill_rr_qc(dc, badge_rc, 8.0f, amber_bg);
        draw_lucide_icon(dc, LucideIcon::StickyNote, left + 13.0f, body.top + pad_t + 13.0f, 14.0f, amber_fg, 2.0f);

        draw_text_qc(
            dc, dwrite, tr("Catatan Cepat", "Quick Note"),
            D2D1::RectF(left + 35.0f, body.top + pad_t, right - 120.0f, body.top + pad_t + 26.0f),
            12.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, text_sub
        );

        std::string sc = st.shortcut_label.empty() ? "CTRL SHIFT N" : st.shortcut_label;
        float sc_w = measure_dwrite_text_width(dwrite, utf8_to_wide_qc(sc), L"Consolas", 10.5f, DWRITE_FONT_WEIGHT_MEDIUM) + 14.0f;
        D2D1_RECT_F sc_rc = D2D1::RectF(right - sc_w, body.top + pad_t + 3.0f, right, body.top + pad_t + 23.0f);
        stroke_rr_qc(dc, sc_rc, 6.0f, divider_col, 1.0f);
        draw_text_qc(dc, dwrite, sc, sc_rc, 10.0f, DWRITE_FONT_WEIGHT_MEDIUM, text_sub, DWRITE_TEXT_ALIGNMENT_CENTER, false, L"Consolas");

        // Multiline input box with subtle left color accent strip
        D2D1_COLOR_F inp_bg = is_light ? D2D1::ColorF(0, 0, 0, 0.04f * alpha) : D2D1::ColorF(1, 1, 1, 0.055f * alpha);
        fill_rr_qc(dc, l.input_box, 10.0f, inp_bg);
        D2D1_COLOR_F inp_brd = sel_dot;
        inp_brd.a = 0.45f * alpha;
        stroke_rr_qc(dc, l.input_box, 10.0f, inp_brd, 1.2f);
        fill_rr_qc(dc, D2D1::RectF(l.input_box.left + 4.0f, l.input_box.top + 8.0f, l.input_box.left + 7.0f, l.input_box.bottom - 8.0f), 1.5f, sel_dot);

        D2D1_RECT_F inp_inner = D2D1::RectF(l.input_box.left + 15.0f, l.input_box.top + 8.0f, l.input_box.right - 12.0f, l.input_box.bottom - 8.0f);
        if (st.input_text.empty()) {
            draw_text_qc(
                dc, dwrite,
                tr("Tulis ide, link, atau catatan kilat... (Shift+Enter baris baru)", "Jot down a thought, link, or note... (Shift+Enter newline)"),
                inp_inner, 13.0f, DWRITE_FONT_WEIGHT_NORMAL,
                is_light ? rgba_u32(0x667085, 0.85f * alpha) : rgba_u32(0x8B8B95, 0.90f * alpha),
                DWRITE_TEXT_ALIGNMENT_LEADING, true
            );
            draw_text_with_caret_qc(dc, dwrite, "", inp_inner, 13.5f, DWRITE_FONT_WEIGHT_MEDIUM, text_main, sel_dot, st.caret_visible, true);
        } else {
            draw_text_with_caret_qc(dc, dwrite, st.input_text, inp_inner, 13.5f, DWRITE_FONT_WEIGHT_MEDIUM, text_main, sel_dot, st.caret_visible, true);
        }

        // Color dots
        for (int i = 0; i < 4; ++i) {
            const D2D1_RECT_F& drc = l.color_dots[static_cast<size_t>(i)];
            float cx = (drc.left + drc.right) * 0.5f;
            float cy = (drc.top + drc.bottom) * 0.5f;
            bool selected = (st.note_color_idx == i);
            bool hov = (inter.hovered == NotchQuickCaptureHitZone::NoteColorDot && inter.hovered_id == i);
            if (selected || hov) {
                D2D1_RECT_F ring = D2D1::RectF(cx - 9.0f, cy - 9.0f, cx + 9.0f, cy + 9.0f);
                stroke_rr_qc(dc, ring, 9.0f, selected ? text_main : text_sub, selected ? 1.5f : 1.0f);
            }
            D2D1_RECT_F dot = D2D1::RectF(cx - 5.5f, cy - 5.5f, cx + 5.5f, cy + 5.5f);
            fill_rr_qc(dc, dot, 5.5f, note_dot_color(i, is_light, alpha));
        }

        // Pin toggle
        bool h_pin = (inter.hovered == NotchQuickCaptureHitZone::NotePinToggle);
        D2D1_COLOR_F pbg = st.note_pinned ? amber_bg : (h_pin ? chip_hover : chip_bg);
        D2D1_COLOR_F pfg = st.note_pinned ? amber_fg : text_sub;
        fill_rr_qc(dc, l.pin_toggle, 14.0f, pbg);
        if (st.note_pinned) {
            D2D1_COLOR_F pbrd = amber_fg;
            pbrd.a = 0.45f * alpha;
            stroke_rr_qc(dc, l.pin_toggle, 14.0f, pbrd, 1.0f);
        }
        draw_lucide_icon(dc, LucideIcon::Pin, l.pin_toggle.left + 13.0f, (l.pin_toggle.top + l.pin_toggle.bottom) * 0.5f, 11.5f, pfg, 2.0f);
        draw_text_qc(
            dc, dwrite, st.note_pinned ? tr("Disematkan", "Pinned") : tr("Sematkan", "Pin"),
            D2D1::RectF(l.pin_toggle.left + 23.0f, l.pin_toggle.top, l.pin_toggle.right - 8.0f, l.pin_toggle.bottom),
            11.5f, DWRITE_FONT_WEIGHT_MEDIUM, pfg
        );

        // Cancel & Save buttons
        bool h_can = (inter.hovered == NotchQuickCaptureHitZone::CancelBtn);
        if (h_can) fill_rr_qc(dc, l.btn_cancel, 9.0f, chip_hover);
        draw_text_qc(dc, dwrite, tr("Batal", "Cancel"), l.btn_cancel, 12.0f, DWRITE_FONT_WEIGHT_MEDIUM, text_sub, DWRITE_TEXT_ALIGNMENT_CENTER);

        bool can_save = !st.input_text.empty() && st.input_text.find_first_not_of(" \t\r\n") != std::string::npos;
        bool h_save = (inter.hovered == NotchQuickCaptureHitZone::SaveBtn);
        D2D1_COLOR_F sbg = can_save ? primary_bg : chip_bg;
        if (can_save && h_save) sbg.a *= 0.88f;
        D2D1_COLOR_F sfg = can_save ? primary_fg : text_sub;
        fill_rr_qc(dc, l.btn_save, 15.0f, sbg);
        draw_text_qc(
            dc, dwrite, tr("Simpan", "Save"),
            D2D1::RectF(l.btn_save.left + 8.0f, l.btn_save.top, l.btn_save.right - 22.0f, l.btn_save.bottom),
            12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, sfg, DWRITE_TEXT_ALIGNMENT_CENTER
        );
        draw_lucide_icon(dc, LucideIcon::CornerDownLeft, l.btn_save.right - 14.0f, (l.btn_save.top + l.btn_save.bottom) * 0.5f, 11.5f, sfg, 2.1f);
        return;
    }

    // === SAVED CONFIRMATION STATE ===
    D2D1_RECT_F ok_badge = D2D1::RectF(left, body.top + pad_t + 2.0f, left + 30.0f, body.top + pad_t + 32.0f);
    fill_rr_qc(dc, ok_badge, 15.0f, is_light ? rgba_u32(0x047857, 0.14f * alpha) : rgba_u32(0x4ADE80, 0.16f * alpha));
    draw_lucide_icon(dc, LucideIcon::Check, left + 15.0f, body.top + pad_t + 17.0f, 15.0f, success_fg, 2.3f);

    draw_text_qc(
        dc, dwrite, tr("Catatan disimpan", "Note saved"),
        D2D1::RectF(left + 40.0f, body.top + pad_t, l.btn_undo.left - 10.0f, body.top + pad_t + 16.0f),
        11.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, success_fg
    );
    draw_text_qc(
        dc, dwrite, st.saved_title,
        D2D1::RectF(left + 40.0f, body.top + pad_t + 16.0f, l.btn_undo.left - 10.0f, body.top + pad_t + 36.0f),
        13.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, text_main
    );

    bool h_undo = (inter.hovered == NotchQuickCaptureHitZone::UndoBtn);
    fill_rr_qc(dc, l.btn_undo, 14.0f, h_undo ? chip_hover : chip_bg);
    draw_lucide_icon(dc, LucideIcon::RotateCcw, l.btn_undo.left + 13.0f, (l.btn_undo.top + l.btn_undo.bottom) * 0.5f, 11.5f, text_main, 2.0f);
    draw_text_qc(
        dc, dwrite, tr("Urungkan", "Undo"),
        D2D1::RectF(l.btn_undo.left + 23.0f, l.btn_undo.top, l.btn_undo.right - 8.0f, l.btn_undo.bottom),
        11.5f, DWRITE_FONT_WEIGHT_MEDIUM, text_main
    );

    float div_y = body.top + pad_t + 48.0f;
    fill_rr_qc(dc, D2D1::RectF(left, div_y, right, div_y + 1.0f), 0.5f, divider_col);

    auto recent = collect_recent_notes(notes);
    draw_text_qc(
        dc, dwrite, tr("Catatan terbaru", "Recent notes"),
        D2D1::RectF(left, div_y + 8.0f, left + 180.0f, div_y + 26.0f),
        11.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, text_sub
    );
    char cnt_buf[32]{};
    std::snprintf(cnt_buf, sizeof(cnt_buf), is_id_ui() ? "%d catatan" : "%d notes", static_cast<int>(notes.notes.size()));
    draw_text_qc(
        dc, dwrite, cnt_buf,
        D2D1::RectF(right - 120.0f, div_y + 8.0f, right, div_y + 26.0f),
        11.0f, DWRITE_FONT_WEIGHT_MEDIUM, text_sub, DWRITE_TEXT_ALIGNMENT_TRAILING
    );

    for (int i = 0; i < l.saved_row_count && i < 3; ++i) {
        const NotchNoteItem* n = recent[static_cast<size_t>(i)];
        const D2D1_RECT_F& rrc = l.saved_rows[static_cast<size_t>(i)];
        bool hov = (inter.hovered == NotchQuickCaptureHitZone::NoteSavedRow && inter.hovered_id == n->id);
        fill_rr_qc(dc, rrc, 10.0f, hov ? chip_hover : chip_bg);

        D2D1_COLOR_F ndot = note_dot_color(n->color_idx, is_light, alpha);
        fill_rr_qc(dc, D2D1::RectF(rrc.left + 10.0f, rrc.top + 10.0f, rrc.left + 13.5f, rrc.bottom - 10.0f), 1.8f, ndot);

        float right_lim = rrc.right - 10.0f;
        if (n->pinned) {
            draw_lucide_icon(dc, LucideIcon::Pin, right_lim - 7.0f, (rrc.top + rrc.bottom) * 0.5f, 11.5f, amber_fg, 2.0f);
            right_lim -= 20.0f;
        }
        if (n->id == st.saved_id) {
            std::string nlbl = tr("Baru", "New");
            float nw = measure_chip_w(dwrite, nlbl, 10.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, 7.0f);
            D2D1_RECT_F nrc = D2D1::RectF(right_lim - nw, (rrc.top + rrc.bottom) * 0.5f - 9.5f, right_lim, (rrc.top + rrc.bottom) * 0.5f + 9.5f);
            fill_rr_qc(dc, nrc, 7.0f, amber_bg);
            draw_text_qc(dc, dwrite, nlbl, nrc, 10.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, amber_fg, DWRITE_TEXT_ALIGNMENT_CENTER);
            right_lim = nrc.left - 6.0f;
        }

        draw_text_qc(
            dc, dwrite, n->title.empty() ? tr("Tanpa judul", "Untitled") : n->title,
            D2D1::RectF(rrc.left + 22.0f, rrc.top + 4.0f, right_lim, rrc.top + 21.0f),
            12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, text_main
        );
        std::string preview = n->content;
        if (!n->title.empty() && preview.size() > n->title.size() &&
            preview.compare(0, n->title.size(), n->title) == 0 &&
            (preview[n->title.size()] == '\n' || preview[n->title.size()] == '\r')) {
            preview = preview.substr(n->title.size() + 1);
        }
        for (char& c : preview) {
            if (c == '\r' || c == '\n') c = ' ';
        }
        size_t pa = preview.find_first_not_of(" \t");
        if (pa != std::string::npos) {
            preview = preview.substr(pa);
        } else {
            preview.clear();
        }
        if (!preview.empty() && preview != n->title) {
            draw_text_qc(
                dc, dwrite, preview,
                D2D1::RectF(rrc.left + 22.0f, rrc.top + 20.0f, right_lim, rrc.bottom - 4.0f),
                10.5f, DWRITE_FONT_WEIGHT_NORMAL, text_sub
            );
        }
    }

    draw_text_qc(
        dc, dwrite, tr("Enter atau Esc untuk tutup", "Enter or Esc to close"),
        D2D1::RectF(left, l.btn_open_full.top, l.btn_open_full.left - 8.0f, l.btn_open_full.bottom),
        10.5f, DWRITE_FONT_WEIGHT_NORMAL, text_sub
    );
    bool h_open = (inter.hovered == NotchQuickCaptureHitZone::OpenFullBtn);
    if (h_open) fill_rr_qc(dc, l.btn_open_full, 12.0f, chip_hover);
    draw_text_qc(
        dc, dwrite, tr("Buka catatan", "Open notes"),
        D2D1::RectF(l.btn_open_full.left + 6.0f, l.btn_open_full.top, l.btn_open_full.right - 16.0f, l.btn_open_full.bottom),
        11.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, accent_fg, DWRITE_TEXT_ALIGNMENT_TRAILING
    );
    draw_lucide_icon(
        dc, LucideIcon::ChevronRight,
        l.btn_open_full.right - 9.0f, (l.btn_open_full.top + l.btn_open_full.bottom) * 0.5f,
        12.0f, accent_fg, 2.2f
    );
}

} // namespace

std::vector<int> quick_todo_upcoming_ids(const NotchTodoState& todos) {
    auto upcoming = collect_upcoming_todos(todos);
    std::vector<int> ids;
    ids.reserve(upcoming.size());
    for (const auto* it : upcoming) ids.push_back(it->id);
    return ids;
}

void quick_capture_compute_dimensions(
    const NotchQuickCaptureState& st,
    bool is_island,
    bool ears_enabled,
    float& out_w,
    float& out_h,
    float& out_rb,
    float& out_re
) {
    out_rb = is_island ? 28.0f : 26.0f;
    out_re = (is_island || !ears_enabled) ? 0.0f : 18.0f;

    if (st.kind == NotchQuickCaptureKind::QuickTodo) {
        out_w = 552.0f;
        if (st.saved) {
            out_h = is_island ? 308.0f : 298.0f;
        } else if (st.has_effective_due()) {
            float extra = st.custom_picker_open ? 34.0f : 0.0f;
            out_h = (is_island ? 232.0f : 222.0f) + extra;
        } else {
            out_h = is_island ? 196.0f : 186.0f;
        }
        return;
    }

    // QuickNote
    out_w = 512.0f;
    if (st.saved) {
        out_h = is_island ? 304.0f : 294.0f;
    } else {
        out_h = is_island ? 184.0f : 174.0f;
    }
}

void draw_notch_quick_capture(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& body_rect,
    const NotchQuickCaptureState& state,
    const NotchQuickCaptureInteraction& inter,
    const NotchTodoState& todos,
    const NotchNotesState& notes,
    bool is_light,
    float alpha
) {
    if (!dc || state.kind == NotchQuickCaptureKind::None || alpha <= 0.01f) return;
    if (state.kind == NotchQuickCaptureKind::QuickTodo) {
        draw_quick_todo_card(dc, dwrite, body_rect, state, inter, todos, is_light, alpha);
    } else if (state.kind == NotchQuickCaptureKind::QuickNote) {
        draw_quick_note_card(dc, dwrite, body_rect, state, inter, notes, is_light, alpha);
    }
}

NotchQuickCaptureHitResult hit_test_notch_quick_capture(
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& body_rect,
    const NotchQuickCaptureState& state,
    const NotchTodoState& todos,
    const NotchNotesState& notes,
    float x_dip,
    float y_dip
) {
    NotchQuickCaptureHitResult res{};
    if (state.kind == NotchQuickCaptureKind::None || !pt_in_rect_qc(body_rect, x_dip, y_dip)) {
        return res;
    }
    res.zone = NotchQuickCaptureHitZone::Body;

    if (state.kind == NotchQuickCaptureKind::QuickTodo) {
        QuickTodoLayout l = compute_quick_todo_layout(body_rect, state, todos, dwrite);
        if (!state.saved) {
            if (pt_in_rect_qc(l.btn_save, x_dip, y_dip)) { res.zone = NotchQuickCaptureHitZone::SaveBtn; return res; }
            if (pt_in_rect_qc(l.btn_cancel, x_dip, y_dip)) { res.zone = NotchQuickCaptureHitZone::CancelBtn; return res; }
            if (pt_in_rect_qc(l.input_box, x_dip, y_dip)) { res.zone = NotchQuickCaptureHitZone::InputBox; return res; }
            if (state.has_effective_due()) {
                if (pt_in_rect_qc(l.chip_due, x_dip, y_dip)) { res.zone = NotchQuickCaptureHitZone::TodoDateChipClear; return res; }
                if (pt_in_rect_qc(l.chip_set_time, x_dip, y_dip)) { res.zone = NotchQuickCaptureHitZone::TodoSetTimeBtn; return res; }
                if (pt_in_rect_qc(l.chip_remind, x_dip, y_dip)) { res.zone = NotchQuickCaptureHitZone::TodoRemindToggle; return res; }
                if (state.custom_picker_open) {
                    if (pt_in_rect_qc(l.picker_day_prev, x_dip, y_dip)) { res.zone = NotchQuickCaptureHitZone::TodoPickerDayPrev; return res; }
                    if (pt_in_rect_qc(l.picker_day_next, x_dip, y_dip)) { res.zone = NotchQuickCaptureHitZone::TodoPickerDayNext; return res; }
                    if (pt_in_rect_qc(l.picker_time_prev, x_dip, y_dip)) { res.zone = NotchQuickCaptureHitZone::TodoPickerTimePrev; return res; }
                    if (pt_in_rect_qc(l.picker_time_next, x_dip, y_dip)) { res.zone = NotchQuickCaptureHitZone::TodoPickerTimeNext; return res; }
                }
                for (int i = 0; i < 5; ++i) {
                    if (pt_in_rect_qc(l.repeat_chips[static_cast<size_t>(i)], x_dip, y_dip)) {
                        res.zone = NotchQuickCaptureHitZone::TodoRepeatChip;
                        res.id = i;
                        return res;
                    }
                }
            } else {
                if (pt_in_rect_qc(l.preset_today, x_dip, y_dip)) { res.zone = NotchQuickCaptureHitZone::TodoPresetToday; return res; }
                if (pt_in_rect_qc(l.preset_tomorrow, x_dip, y_dip)) { res.zone = NotchQuickCaptureHitZone::TodoPresetTomorrow; return res; }
                if (pt_in_rect_qc(l.preset_weekend, x_dip, y_dip)) { res.zone = NotchQuickCaptureHitZone::TodoPresetWeekend; return res; }
                if (pt_in_rect_qc(l.chip_set_time, x_dip, y_dip)) { res.zone = NotchQuickCaptureHitZone::TodoSetTimeBtn; return res; }
            }
        } else {
            if (pt_in_rect_qc(l.btn_undo, x_dip, y_dip)) { res.zone = NotchQuickCaptureHitZone::UndoBtn; return res; }
            if (pt_in_rect_qc(l.btn_open_full, x_dip, y_dip)) { res.zone = NotchQuickCaptureHitZone::OpenFullBtn; return res; }
            for (int i = 0; i < l.saved_row_count && i < 3; ++i) {
                if (pt_in_rect_qc(l.saved_rows[static_cast<size_t>(i)], x_dip, y_dip)) {
                    res.zone = NotchQuickCaptureHitZone::TodoSavedRow;
                    res.id = l.saved_row_ids[static_cast<size_t>(i)];
                    return res;
                }
            }
        }
        return res;
    }

    QuickNoteLayout l = compute_quick_note_layout(body_rect, state, notes, dwrite);
    if (!state.saved) {
        if (pt_in_rect_qc(l.btn_save, x_dip, y_dip)) { res.zone = NotchQuickCaptureHitZone::SaveBtn; return res; }
        if (pt_in_rect_qc(l.btn_cancel, x_dip, y_dip)) { res.zone = NotchQuickCaptureHitZone::CancelBtn; return res; }
        if (pt_in_rect_qc(l.pin_toggle, x_dip, y_dip)) { res.zone = NotchQuickCaptureHitZone::NotePinToggle; return res; }
        for (int i = 0; i < 4; ++i) {
            if (pt_in_rect_qc(l.color_dots[static_cast<size_t>(i)], x_dip, y_dip)) {
                res.zone = NotchQuickCaptureHitZone::NoteColorDot;
                res.id = i;
                return res;
            }
        }
        if (pt_in_rect_qc(l.input_box, x_dip, y_dip)) { res.zone = NotchQuickCaptureHitZone::InputBox; return res; }
    } else {
        if (pt_in_rect_qc(l.btn_undo, x_dip, y_dip)) { res.zone = NotchQuickCaptureHitZone::UndoBtn; return res; }
        if (pt_in_rect_qc(l.btn_open_full, x_dip, y_dip)) { res.zone = NotchQuickCaptureHitZone::OpenFullBtn; return res; }
        for (int i = 0; i < l.saved_row_count && i < 3; ++i) {
            if (pt_in_rect_qc(l.saved_rows[static_cast<size_t>(i)], x_dip, y_dip)) {
                res.zone = NotchQuickCaptureHitZone::NoteSavedRow;
                res.id = l.saved_row_ids[static_cast<size_t>(i)];
                return res;
            }
        }
    }
    return res;
}

} // namespace gili
