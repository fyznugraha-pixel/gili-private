#include "notch/notch_dropshelf_panel.h"
#include "core/i18n.h"
#include "notch/notch_idle_glyphs.h"
#include "notch/notch_lucide_icons.h"
#include "notch/notch_media_types.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <filesystem>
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

std::string to_utf8_str(const std::wstring& w) {
    if (w.empty()) return {};
    int len = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    if (len <= 0) return {};
    std::string out(static_cast<size_t>(len), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), out.data(), len, nullptr, nullptr);
    return out;
}

std::string to_lower_ascii(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string to_upper_ascii(std::string s) {
    for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}

void draw_shelf_text(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const std::wstring& text,
    float font_size,
    DWRITE_FONT_WEIGHT weight,
    const D2D1_RECT_F& rect,
    D2D1_COLOR_F color,
    DWRITE_TEXT_ALIGNMENT align = DWRITE_TEXT_ALIGNMENT_LEADING
) {
    if (!dc || !dwrite || text.empty()) return;
    float scaled_size = (font_size >= 9.0f) ? (font_size * notch_get_global_font_scale()) : font_size;
    winrt::com_ptr<IDWriteTextFormat> fmt;
    if (FAILED(dwrite->CreateTextFormat(L"Segoe UI", nullptr, weight, DWRITE_FONT_STYLE_NORMAL,
            DWRITE_FONT_STRETCH_NORMAL, scaled_size, L"en-us", fmt.put()))) return;
    fmt->SetTextAlignment(align);
    fmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    DWRITE_TRIMMING trim{ DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0 };
    winrt::com_ptr<IDWriteInlineObject> ell;
    if (SUCCEEDED(dwrite->CreateEllipsisTrimmingSign(fmt.get(), ell.put()))) {
        fmt->SetTrimming(&trim, ell.get());
    }
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (SUCCEEDED(dc->CreateSolidColorBrush(color, br.put()))) {
        dc->DrawText(text.c_str(), static_cast<UINT32>(text.size()), fmt.get(), rect, br.get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
    }
}

struct FileIconSpec {
    LucideIcon icon;
    D2D1_COLOR_F color;
};

FileIconSpec get_file_icon_spec(const std::string& ext, bool is_light, float alpha) {
    std::string e = to_lower_ascii(ext);
    if (!e.empty() && e[0] == '.') e.erase(e.begin());
    if (e == "folder") {
        return { LucideIcon::Folder, is_light ? D2D1::ColorF(0.06f, 0.45f, 0.78f, alpha) : D2D1::ColorF(0.38f, 0.76f, 0.99f, alpha) };
    }
    if (e == "mp4" || e == "mkv" || e == "avi" || e == "mov" || e == "webm") {
        return { LucideIcon::Film, is_light ? D2D1::ColorF(0.06f, 0.45f, 0.78f, alpha) : D2D1::ColorF(0.49f, 0.83f, 0.99f, alpha) };
    }
    if (e == "mp3" || e == "wav" || e == "flac" || e == "m4a" || e == "ogg") {
        return { LucideIcon::Music2, is_light ? D2D1::ColorF(0.06f, 0.45f, 0.78f, alpha) : D2D1::ColorF(0.49f, 0.83f, 0.99f, alpha) };
    }
    if (e == "png" || e == "jpg" || e == "jpeg" || e == "webp" || e == "gif" || e == "svg" || e == "bmp") {
        return { LucideIcon::Image, is_light ? D2D1::ColorF(0.06f, 0.45f, 0.78f, alpha) : D2D1::ColorF(0.49f, 0.83f, 0.99f, alpha) };
    }
    if (e == "ts" || e == "tsx" || e == "js" || e == "jsx" || e == "json" || e == "rs" || e == "py" || e == "cpp" || e == "h") {
        return { LucideIcon::Code2, is_light ? D2D1::ColorF(0.16f, 0.20f, 0.28f, 0.90f * alpha) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.90f * alpha) };
    }
    if (e == "pdf" || e == "doc" || e == "docx" || e == "txt" || e == "md" || e == "xlsx" || e == "pptx") {
        return { LucideIcon::FileText, is_light ? D2D1::ColorF(0.16f, 0.20f, 0.28f, 0.90f * alpha) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.90f * alpha) };
    }
    if (e == "zip" || e == "rar" || e == "7z" || e == "tar" || e == "gz") {
        return { LucideIcon::Archive, is_light ? D2D1::ColorF(0.76f, 0.50f, 0.04f, alpha) : D2D1::ColorF(0.99f, 0.83f, 0.30f, alpha) };
    }
    return { LucideIcon::File, is_light ? D2D1::ColorF(0.32f, 0.36f, 0.44f, 0.85f * alpha) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.62f * alpha) };
}

struct ShelfToolbarRects {
    D2D1_RECT_F count_pill{};
    D2D1_RECT_F btn_drag_sel{};
    D2D1_RECT_F btn_send{};
    D2D1_RECT_F btn_receive{};
    D2D1_RECT_F btn_select_all{};
    D2D1_RECT_F btn_clear{};
    D2D1_RECT_F btn_settings{};
    D2D1_RECT_F row_clip{};
    D2D1_RECT_F scroll_left{};
    D2D1_RECT_F scroll_right{};
};

ShelfToolbarRects compute_filled_rects(const D2D1_RECT_F& cr, int selected_count) {
    ShelfToolbarRects r{};
    float l = cr.left + 18.0f;
    float rt = cr.right - 18.0f;
    float ty = cr.top + 4.0f;
    float th = 26.0f;

    r.count_pill = D2D1::RectF(l, ty + 2.0f, l + 54.0f, ty + th - 2.0f);

    float x = rt;
    r.btn_settings = D2D1::RectF(x - 26.0f, ty, x, ty + th); x -= 30.0f;
    float clear_w = (selected_count > 0) ? 64.0f : 58.0f;
    r.btn_clear = D2D1::RectF(x - clear_w, ty, x, ty + th); x -= (clear_w + 5.0f);
    r.btn_select_all = D2D1::RectF(x - 68.0f, ty, x, ty + th); x -= 73.0f;
    r.btn_receive = D2D1::RectF(x - 70.0f, ty, x, ty + th); x -= 75.0f;
    float send_w = (selected_count > 0) ? 86.0f : 102.0f;
    r.btn_send = D2D1::RectF(x - send_w, ty, x, ty + th); x -= (send_w + 5.0f);
    if (selected_count > 0) {
        r.btn_drag_sel = D2D1::RectF(x - 74.0f, ty, x, ty + th);
    }

    r.row_clip = D2D1::RectF(l, ty + th + 8.0f, rt, cr.bottom - 2.0f);
    float mid_y = r.row_clip.top + 47.0f;
    r.scroll_left = D2D1::RectF(l, mid_y - 14.0f, l + 28.0f, mid_y + 14.0f);
    r.scroll_right = D2D1::RectF(rt - 28.0f, mid_y - 14.0f, rt, mid_y + 14.0f);
    return r;
}

struct EmptyRects {
    D2D1_RECT_F drop_box{};
    D2D1_RECT_F btn_choose{};
    D2D1_RECT_F btn_receive{};
    D2D1_RECT_F btn_settings{};
};

EmptyRects compute_empty_rects(const D2D1_RECT_F& cr) {
    EmptyRects r{};
    r.drop_box = D2D1::RectF(cr.left + 22.0f, cr.top + 6.0f, cr.right - 22.0f, cr.bottom - 6.0f);
    float cx = (r.drop_box.left + r.drop_box.right) * 0.5f;
    float by = r.drop_box.bottom - 40.0f;
    float choose_w = 104.0f;
    float recv_w = 152.0f;
    float set_w = 28.0f;
    float gap = 8.0f;
    float total_w = choose_w + gap + recv_w + gap + set_w;
    float x = cx - total_w * 0.5f;
    r.btn_choose = D2D1::RectF(x, by, x + choose_w, by + 28.0f); x += choose_w + gap;
    r.btn_receive = D2D1::RectF(x, by, x + recv_w, by + 28.0f); x += recv_w + gap;
    r.btn_settings = D2D1::RectF(x, by, x + set_w, by + 28.0f);
    return r;
}

struct ShelfSettingsRects {
    D2D1_RECT_F btn_back{};
    D2D1_RECT_F left_card{};
    D2D1_RECT_F right_card{};
    D2D1_RECT_F auto_remove_row{};
    D2D1_RECT_F tips_box{};
    D2D1_RECT_F btn_open_folder{};
    D2D1_RECT_F btn_clear_cache{};
};

ShelfSettingsRects compute_shelf_settings_rects(const D2D1_RECT_F& cr) {
    ShelfSettingsRects r{};
    float l = cr.left + 22.0f;
    float rt = cr.right - 22.0f;
    r.btn_back = D2D1::RectF(l, cr.top + 3.0f, l + 116.0f, cr.top + 27.0f);
    float body_top = cr.top + 35.0f;
    float body_bot = cr.bottom - 4.0f;
    float mid = (l + rt) * 0.5f;
    r.left_card = D2D1::RectF(l, body_top, mid - 6.0f, body_bot);
    r.right_card = D2D1::RectF(mid + 6.0f, body_top, rt, body_bot);
    r.auto_remove_row = D2D1::RectF(r.left_card.left + 10.0f, r.left_card.top + 36.0f, r.left_card.right - 10.0f, r.left_card.top + 84.0f);
    r.tips_box = D2D1::RectF(r.left_card.left + 10.0f, r.auto_remove_row.bottom + 8.0f, r.left_card.right - 10.0f, r.left_card.bottom - 10.0f);
    float rtop = r.right_card.top + 36.0f;
    float rh = (r.right_card.bottom - 10.0f - rtop - 8.0f) * 0.5f;
    r.btn_open_folder = D2D1::RectF(r.right_card.left + 10.0f, rtop, r.right_card.right - 10.0f, rtop + rh);
    r.btn_clear_cache = D2D1::RectF(r.right_card.left + 10.0f, rtop + rh + 8.0f, r.right_card.right - 10.0f, rtop + rh * 2.0f + 8.0f);
    return r;
}

struct TransferModalRects {
    D2D1_RECT_F panel{};
    D2D1_RECT_F btn_back{};
    D2D1_RECT_F qr_box{};
    D2D1_RECT_F btn_copy_url{};
    D2D1_RECT_F btn_cancel{};
};

TransferModalRects compute_transfer_rects(const D2D1_RECT_F& cr) {
    TransferModalRects r{};
    r.panel = D2D1::RectF(cr.left + 14.0f, cr.top + 2.0f, cr.right - 14.0f, cr.bottom - 2.0f);
    r.btn_back = D2D1::RectF(r.panel.left + 10.0f, r.panel.top + 6.0f, r.panel.left + 34.0f, r.panel.top + 30.0f);
    float body_top = r.panel.top + 40.0f;
    float qr_sz = std::min(122.0f, r.panel.bottom - body_top - 8.0f);
    r.qr_box = D2D1::RectF(r.panel.left + 18.0f, body_top, r.panel.left + 18.0f + qr_sz, body_top + qr_sz);
    float rx = r.qr_box.right + 18.0f;
    float rright = r.panel.right - 18.0f;
    r.btn_copy_url = D2D1::RectF(rright - 74.0f, r.qr_box.bottom - 58.0f, rright, r.qr_box.bottom - 34.0f);
    r.btn_cancel = D2D1::RectF(rx, r.qr_box.bottom - 26.0f, rx + 118.0f, r.qr_box.bottom);
    return r;
}

void draw_qr_placeholder(ID2D1DeviceContext* dc, const D2D1_RECT_F& box, float alpha) {
    winrt::com_ptr<ID2D1SolidColorBrush> wbr, bbr;
    dc->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, alpha), wbr.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(0.05f, 0.05f, 0.08f, alpha), bbr.put());
    if (!wbr || !bbr) return;
    dc->FillRoundedRectangle(D2D1::RoundedRect(box, 12.0f, 12.0f), wbr.get());
    float pad = 8.0f;
    constexpr int N = 15;
    float cell = (box.right - box.left - pad * 2.0f) / static_cast<float>(N);
    auto is_finder = [&](int r, int c) {
        auto in_sq = [&](int r0, int c0) {
            int dr = r - r0, dc2 = c - c0;
            if (dr < 0 || dr >= 5 || dc2 < 0 || dc2 >= 5) return false;
            return (dr == 0 || dr == 4 || dc2 == 0 || dc2 == 4 || (dr == 2 && dc2 == 2));
        };
        return in_sq(0, 0) || in_sq(0, N - 5) || in_sq(N - 5, 0);
    };
    for (int r = 0; r < N; ++r) {
        for (int c = 0; c < N; ++c) {
            bool on = is_finder(r, c);
            bool in_finder_zone = (r < 6 && c < 6) || (r < 6 && c >= N - 6) || (r >= N - 6 && c < 6);
            if (!in_finder_zone) {
                uint32_t h = static_cast<uint32_t>(r * 31 + c * 17 + 7);
                on = ((h ^ (h >> 3)) & 1u) != 0;
            }
            if (on) {
                float x0 = box.left + pad + static_cast<float>(c) * cell;
                float y0 = box.top + pad + static_cast<float>(r) * cell;
                dc->FillRectangle(D2D1::RectF(x0, y0, x0 + cell + 0.25f, y0 + cell + 0.25f), bbr.get());
            }
        }
    }
}

void draw_qr_matrix(ID2D1DeviceContext* dc, const D2D1_RECT_F& box, int qr_size, const std::string& qr_bits, float alpha) {
    winrt::com_ptr<ID2D1SolidColorBrush> wbr, bbr;
    dc->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, alpha), wbr.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(0.03f, 0.03f, 0.05f, alpha), bbr.put());
    if (!wbr || !bbr) return;
    dc->FillRoundedRectangle(D2D1::RoundedRect(box, 10.0f, 10.0f), wbr.get());
    if (qr_size > 0 && static_cast<int>(qr_bits.size()) == qr_size * qr_size) {
        const float box_w = box.right - box.left;
        const float quiet = 8.0f;
        const float cell = (box_w - quiet * 2.0f) / static_cast<float>(qr_size);
        for (int r = 0; r < qr_size; ++r) {
            for (int c = 0; c < qr_size; ++c) {
                if (qr_bits[static_cast<size_t>(r * qr_size + c)] == '1') {
                    float x0 = box.left + quiet + static_cast<float>(c) * cell;
                    float y0 = box.top + quiet + static_cast<float>(r) * cell;
                    dc->FillRectangle(D2D1::RectF(x0, y0, x0 + cell + 0.35f, y0 + cell + 0.35f), bbr.get());
                }
            }
        }
        return;
    }
    draw_qr_placeholder(dc, box, alpha);
}

} // namespace

float shelf_compute_max_scroll_x(const D2D1_RECT_F& content_rect, const NotchDropShelfState& st) {
    ShelfToolbarRects tr = compute_filled_rects(content_rect, shelf_selected_count(st));
    float total_w = static_cast<float>(st.files.size() + 1) * 148.0f - 10.0f;
    float visible_w = tr.row_clip.right - tr.row_clip.left;
    return std::max(0.0f, total_w - visible_w);
}

bool shelf_is_point_in_file_row(const D2D1_RECT_F& content_rect, float x_dip, float y_dip) {
    ShelfToolbarRects tr = compute_filled_rects(content_rect, 0);
    return pt_in_rect(tr.row_clip, x_dip, y_dip);
}

void populate_demo_dropshelf_state(NotchDropShelfState& st) {
    st.files.clear();
    st.files.push_back({ 1, "LiquidGlass_Spec.pdf", "C:\\Users\\Demo\\Documents\\LiquidGlass_Spec.pdf", "pdf", "2.4 MB", false, false, false });
    st.files.push_back({ 2, "Notch_Banner_4K.png", "C:\\Users\\Demo\\Pictures\\Notch_Banner_4K.png", "png", "1.8 MB", true, true, false });
    st.files.push_back({ 3, "gili-sidecar-v2.zip", "C:\\Users\\Demo\\Downloads\\gili-sidecar-v2.zip", "zip", "14.2 MB", false, false, false });
    st.files.push_back({ 4, "notch_window.cpp", "d:\\kerjaan\\projek-ndiri\\island\\cpp-taskbar\\src\\notch\\notch_window.cpp", "cpp", "48 KB", false, false, false });
    st.next_id = 10;
    st.scroll_x = 0.0f;
}

void shelf_add_file_path(NotchDropShelfState& st, const std::string& full_path) {
    if (full_path.empty()) return;
    std::string low_in = to_lower_ascii(full_path);
    for (auto it = st.files.begin(); it != st.files.end(); ++it) {
        if (to_lower_ascii(it->path) == low_in) {
            NotchShelfFile existing = std::move(*it);
            existing.is_new = true;
            st.files.erase(it);
            st.files.insert(st.files.begin(), std::move(existing));
            st.scroll_x = 0.0f;
            st.scroll_target_x = 0.0f;
            return;
        }
    }

    std::wstring wpath = to_wide(full_path);
    std::filesystem::path p(wpath);
    std::string name = to_utf8_str(p.filename().wstring());
    if (name.empty()) name = full_path;

    std::error_code ec;
    bool is_dir = std::filesystem::is_directory(p, ec);
    std::string ext = is_dir ? "folder" : to_utf8_str(p.extension().wstring());
    if (!ext.empty() && ext[0] == '.') ext.erase(ext.begin());

    std::string size_fmt = is_dir ? "FOLDER" : "FILE";
    if (!is_dir) {
        auto bytes = std::filesystem::file_size(p, ec);
        if (!ec) {
            char buf[32]{};
            if (bytes < 1024) std::snprintf(buf, sizeof(buf), "%llu B", static_cast<unsigned long long>(bytes));
            else if (bytes < 1024 * 1024) std::snprintf(buf, sizeof(buf), "%.1f KB", static_cast<double>(bytes) / 1024.0);
            else if (bytes < 1024ULL * 1024ULL * 1024ULL) std::snprintf(buf, sizeof(buf), "%.1f MB", static_cast<double>(bytes) / (1024.0 * 1024.0));
            else std::snprintf(buf, sizeof(buf), "%.2f GB", static_cast<double>(bytes) / (1024.0 * 1024.0 * 1024.0));
            size_fmt = buf;
        }
    }
    st.files.insert(st.files.begin(), { st.next_id++, name, full_path, ext, size_fmt, false, true, false });
    st.scroll_x = 0.0f;
    st.scroll_target_x = 0.0f;
}

void shelf_remove_file(NotchDropShelfState& st, int file_id) {
    st.files.erase(std::remove_if(st.files.begin(), st.files.end(),
        [file_id](const NotchShelfFile& f) { return f.id == file_id; }), st.files.end());
}

void shelf_toggle_select(NotchDropShelfState& st, int file_id) {
    for (auto& f : st.files) {
        if (f.id == file_id) { f.selected = !f.selected; break; }
    }
}

int shelf_selected_count(const NotchDropShelfState& st) {
    int c = 0;
    for (const auto& f : st.files) if (f.selected) ++c;
    return c;
}

void shelf_toggle_select_all(NotchDropShelfState& st) {
    bool all = !st.files.empty() && shelf_selected_count(st) == static_cast<int>(st.files.size());
    for (auto& f : st.files) f.selected = !all;
}

void shelf_delete_or_clear(NotchDropShelfState& st) {
    int sel = shelf_selected_count(st);
    if (sel > 0 && sel < static_cast<int>(st.files.size())) {
        st.files.erase(std::remove_if(st.files.begin(), st.files.end(),
            [](const NotchShelfFile& f) { return f.selected; }), st.files.end());
    } else {
        st.files.clear();
        st.scroll_x = 0.0f;
    }
}

void draw_notch_dropshelf_panel(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& content_rect,
    const NotchDropShelfState& st,
    const NotchShelfInteraction& inter,
    bool is_light,
    float alpha
) {
    if (!dc || !dwrite || alpha <= 0.02f) return;

    D2D1_COLOR_F fg = is_light ? D2D1::ColorF(0.08f, 0.10f, 0.14f, alpha) : D2D1::ColorF(1, 1, 1, alpha);
    D2D1_COLOR_F sub = is_light ? D2D1::ColorF(0.32f, 0.36f, 0.44f, alpha) : D2D1::ColorF(0.631f, 0.631f, 0.667f, alpha);
    D2D1_COLOR_F muted_fg = is_light ? D2D1::ColorF(0.20f, 0.24f, 0.32f, alpha) : D2D1::ColorF(0.84f, 0.84f, 0.87f, alpha);
    D2D1_COLOR_F blue = D2D1::ColorF(0.22f, 0.51f, 0.96f, alpha);
    D2D1_COLOR_F blue_txt = is_light ? D2D1::ColorF(0.11f, 0.31f, 0.72f, alpha) : D2D1::ColorF(0.75f, 0.86f, 1.0f, alpha);
    D2D1_COLOR_F rose = is_light ? D2D1::ColorF(0.82f, 0.16f, 0.28f, alpha) : D2D1::ColorF(0.98f, 0.44f, 0.52f, alpha);
    D2D1_COLOR_F emerald = is_light ? D2D1::ColorF(0.06f, 0.56f, 0.38f, alpha) : D2D1::ColorF(0.20f, 0.83f, 0.60f, alpha);
    float ink = is_light ? 0.0f : 1.0f;

    // 1. Settings Sub-View (1:1 DropShelfSettingsView.tsx)
    if (st.show_settings) {
        ShelfSettingsRects sr = compute_shelf_settings_rects(content_rect);
        winrt::com_ptr<ID2D1SolidColorBrush> pill_br, card_br, brd_br, inner_br, blue_tint, em_tint, sw_on, sw_off, white_br;
        dc->CreateSolidColorBrush(D2D1::ColorF(ink, ink, ink, (inter.hovered == NotchShelfHitZone::SettingsBackBtn ? 0.12f : 0.06f) * alpha), pill_br.put());
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(1, 1, 1, 0.56f * alpha) : D2D1::ColorF(0.06f, 0.07f, 0.10f, 0.34f * alpha), card_br.put());
        dc->CreateSolidColorBrush(D2D1::ColorF(ink, ink, ink, (is_light ? 0.14f : 0.14f) * alpha), brd_br.put());
        dc->CreateSolidColorBrush(D2D1::ColorF(ink, ink, ink, (is_light ? 0.045f : 0.06f) * alpha), inner_br.put());
        dc->CreateSolidColorBrush(D2D1::ColorF(0.22f, 0.51f, 0.96f, 0.14f * alpha), blue_tint.put());
        dc->CreateSolidColorBrush(D2D1::ColorF(0.20f, 0.83f, 0.60f, 0.14f * alpha), em_tint.put());
        dc->CreateSolidColorBrush(blue, sw_on.put());
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.75f, 0.78f, 0.84f, alpha) : D2D1::ColorF(1, 1, 1, 0.20f * alpha), sw_off.put());
        dc->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, alpha), white_br.put());

        if (pill_br && brd_br) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(sr.btn_back, 12.0f, 12.0f), pill_br.get());
            dc->DrawRoundedRectangle(D2D1::RoundedRect(sr.btn_back, 12.0f, 12.0f), brd_br.get(), 1.0f);
        }
        draw_lucide_icon(dc, LucideIcon::ChevronLeft, sr.btn_back.left + 14.0f, (sr.btn_back.top + sr.btn_back.bottom) * 0.5f, 12.0f, fg, 2.0f);
        draw_shelf_text(dc, dwrite, trw(L"Kembali ke Rak", L"Back to Shelf"), 11.0f, DWRITE_FONT_WEIGHT_MEDIUM,
            D2D1::RectF(sr.btn_back.left + 24.0f, sr.btn_back.top, sr.btn_back.right - 6.0f, sr.btn_back.bottom), fg);
        draw_shelf_text(dc, dwrite, trw(L"Preferensi Rak", L"Shelf Preferences"), 10.0f, DWRITE_FONT_WEIGHT_MEDIUM,
            D2D1::RectF(sr.btn_back.right + 10.0f, sr.btn_back.top, sr.right_card.right, sr.btn_back.bottom), sub, DWRITE_TEXT_ALIGNMENT_TRAILING);

        // Left card: Drag & Drop Behavior + Tips
        if (card_br && brd_br) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(sr.left_card, 14.0f, 14.0f), card_br.get());
            dc->DrawRoundedRectangle(D2D1::RoundedRect(sr.left_card, 14.0f, 14.0f), brd_br.get(), 1.0f);
            dc->FillRoundedRectangle(D2D1::RoundedRect(sr.right_card, 14.0f, 14.0f), card_br.get());
            dc->DrawRoundedRectangle(D2D1::RoundedRect(sr.right_card, 14.0f, 14.0f), brd_br.get(), 1.0f);
        }
        D2D1_RECT_F badge_l = D2D1::RectF(sr.left_card.left + 10.0f, sr.left_card.top + 8.0f, sr.left_card.left + 32.0f, sr.left_card.top + 30.0f);
        if (blue_tint) dc->FillRoundedRectangle(D2D1::RoundedRect(badge_l, 7.0f, 7.0f), blue_tint.get());
        draw_lucide_icon(dc, LucideIcon::FolderDown, (badge_l.left + badge_l.right) * 0.5f, (badge_l.top + badge_l.bottom) * 0.5f, 13.0f, blue, 2.0f);
        draw_shelf_text(dc, dwrite, trw(L"Perilaku Seret & Lepas", L"Drag & Drop Behavior"), 11.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(badge_l.right + 8.0f, badge_l.top, sr.left_card.right - 10.0f, badge_l.bottom), fg);

        if (inner_br && brd_br) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(sr.auto_remove_row, 10.0f, 10.0f), inner_br.get());
            dc->DrawRoundedRectangle(D2D1::RoundedRect(sr.auto_remove_row, 10.0f, 10.0f), brd_br.get(), 1.0f);
        }
        draw_shelf_text(dc, dwrite, trw(L"Hapus otomatis usai diseret", L"Auto-remove after drag"), 11.0f, DWRITE_FONT_WEIGHT_MEDIUM,
            D2D1::RectF(sr.auto_remove_row.left + 10.0f, sr.auto_remove_row.top + 6.0f, sr.auto_remove_row.right - 50.0f, sr.auto_remove_row.top + 22.0f), fg);
        draw_shelf_text(dc, dwrite, trw(L"Hapus file tersimpan setelah dilepas", L"Remove stashed file once dropped"), 9.5f, DWRITE_FONT_WEIGHT_NORMAL,
            D2D1::RectF(sr.auto_remove_row.left + 10.0f, sr.auto_remove_row.top + 23.0f, sr.auto_remove_row.right - 50.0f, sr.auto_remove_row.bottom - 6.0f), sub);
        float sw_x = sr.auto_remove_row.right - 40.0f;
        float sw_y = (sr.auto_remove_row.top + sr.auto_remove_row.bottom) * 0.5f - 9.0f;
        dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(sw_x, sw_y, sw_x + 32.0f, sw_y + 18.0f), 9.0f, 9.0f),
            st.settings.auto_remove_on_drop ? sw_on.get() : sw_off.get());
        if (white_br) {
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(st.settings.auto_remove_on_drop ? (sw_x + 23.0f) : (sw_x + 9.0f), sw_y + 9.0f), 7.0f, 7.0f), white_br.get());
        }

        if (blue_tint) dc->FillRoundedRectangle(D2D1::RoundedRect(sr.tips_box, 10.0f, 10.0f), blue_tint.get());
        draw_lucide_icon(dc, LucideIcon::Info, sr.tips_box.left + 14.0f, (sr.tips_box.top + sr.tips_box.bottom) * 0.5f, 13.0f, blue_txt, 2.0f);
        draw_shelf_text(dc, dwrite, trw(L"Tip: Seret file ke Notch untuk menyimpan.", L"Tip: Drag files directly onto the Notch to stash."), 9.5f, DWRITE_FONT_WEIGHT_NORMAL,
            D2D1::RectF(sr.tips_box.left + 26.0f, sr.tips_box.top, sr.tips_box.right - 8.0f, sr.tips_box.bottom), blue_txt);

        // Right card: Storage & Cache
        D2D1_RECT_F badge_r = D2D1::RectF(sr.right_card.left + 10.0f, sr.right_card.top + 8.0f, sr.right_card.left + 32.0f, sr.right_card.top + 30.0f);
        if (em_tint) dc->FillRoundedRectangle(D2D1::RoundedRect(badge_r, 7.0f, 7.0f), em_tint.get());
        draw_lucide_icon(dc, LucideIcon::FolderOpen, (badge_r.left + badge_r.right) * 0.5f, (badge_r.top + badge_r.bottom) * 0.5f, 13.0f, emerald, 2.0f);
        draw_shelf_text(dc, dwrite, trw(L"Penyimpanan & Cache", L"Storage & Cache"), 11.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(badge_r.right + 8.0f, badge_r.top, sr.right_card.right - 10.0f, badge_r.bottom), fg);

        auto draw_action_row = [&](const D2D1_RECT_F& rc, const std::wstring& title, const std::wstring& subtitle, LucideIcon ic, D2D1_COLOR_F ic_col, bool hovered) {
            winrt::com_ptr<ID2D1SolidColorBrush> rb;
            dc->CreateSolidColorBrush(D2D1::ColorF(ink, ink, ink, (hovered ? 0.08f : 0.04f) * alpha), rb.put());
            if (rb && brd_br) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(rc, 10.0f, 10.0f), rb.get());
                dc->DrawRoundedRectangle(D2D1::RoundedRect(rc, 10.0f, 10.0f), brd_br.get(), 1.0f);
            }
            draw_shelf_text(dc, dwrite, title, 11.0f, DWRITE_FONT_WEIGHT_MEDIUM,
                D2D1::RectF(rc.left + 10.0f, rc.top + 4.0f, rc.right - 32.0f, rc.top + 20.0f),
                ic == LucideIcon::Check ? emerald : fg);
            draw_shelf_text(dc, dwrite, subtitle, 9.5f, DWRITE_FONT_WEIGHT_NORMAL,
                D2D1::RectF(rc.left + 10.0f, rc.top + 20.0f, rc.right - 32.0f, rc.bottom - 4.0f), sub);
            draw_lucide_icon(dc, ic, rc.right - 16.0f, (rc.top + rc.bottom) * 0.5f, 13.5f, ic_col, 2.0f);
        };
        draw_action_row(sr.btn_open_folder, trw(L"Buka Folder Diterima", L"Open Received Folder"), L"Downloads\\Gili Shelf",
            LucideIcon::FolderOpen, sub, inter.hovered == NotchShelfHitZone::SettingsOpenFolderBtn);
        draw_action_row(sr.btn_clear_cache,
            st.settings.cache_cleared ? trw(L"Cache Dibersihkan", L"Cache Cleared") : trw(L"Bersihkan Cache Pratinjau", L"Clear Preview Cache"),
            trw(L"Segarkan pratinjau gambar mini", L"Refresh thumbnail previews"),
            st.settings.cache_cleared ? LucideIcon::Check : LucideIcon::Trash2,
            st.settings.cache_cleared ? emerald : sub,
            inter.hovered == NotchShelfHitZone::SettingsClearCacheBtn);
        return;
    }

    // 2. Empty / Drop Zone State (1:1 DropShelfPanel.tsx:664-718)
    if (st.files.empty()) {
        EmptyRects er = compute_empty_rects(content_rect);
        winrt::com_ptr<ID2D1SolidColorBrush> box_bg, box_brd, icon_bg, btn_bg, btn_brd, blue_bg, blue_brd;
        dc->CreateSolidColorBrush(st.is_drag_over ? D2D1::ColorF(0.22f, 0.51f, 0.96f, 0.12f * alpha) : (is_light ? D2D1::ColorF(1, 1, 1, 0.44f * alpha) : D2D1::ColorF(0.06f, 0.07f, 0.10f, 0.28f * alpha)), box_bg.put());
        dc->CreateSolidColorBrush(st.is_drag_over ? blue : D2D1::ColorF(ink, ink, ink, (is_light ? 0.16f : 0.12f) * alpha), box_brd.put());
        dc->CreateSolidColorBrush(st.is_drag_over ? blue : D2D1::ColorF(ink, ink, ink, 0.06f * alpha), icon_bg.put());
        dc->CreateSolidColorBrush(D2D1::ColorF(ink, ink, ink, 0.05f * alpha), btn_bg.put());
        dc->CreateSolidColorBrush(D2D1::ColorF(ink, ink, ink, 0.14f * alpha), btn_brd.put());
        dc->CreateSolidColorBrush(D2D1::ColorF(0.22f, 0.51f, 0.96f, 0.12f * alpha), blue_bg.put());
        dc->CreateSolidColorBrush(D2D1::ColorF(0.22f, 0.51f, 0.96f, 0.35f * alpha), blue_brd.put());

        winrt::com_ptr<ID2D1StrokeStyle> dashed;
        winrt::com_ptr<ID2D1Factory> factory;
        dc->GetFactory(factory.put());
        if (factory && !st.is_drag_over) {
            D2D1_STROKE_STYLE_PROPERTIES props = D2D1::StrokeStyleProperties();
            props.dashStyle = D2D1_DASH_STYLE_DASH;
            factory->CreateStrokeStyle(props, nullptr, 0, dashed.put());
        }
        if (box_bg && box_brd) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(er.drop_box, 18.0f, 18.0f), box_bg.get());
            dc->DrawRoundedRectangle(D2D1::RoundedRect(er.drop_box, 18.0f, 18.0f), box_brd.get(), st.is_drag_over ? 2.0f : 1.5f, dashed.get());
        }
        float cx = (er.drop_box.left + er.drop_box.right) * 0.5f;
        D2D1_RECT_F ibox = D2D1::RectF(cx - 20.0f, er.drop_box.top + 16.0f, cx + 20.0f, er.drop_box.top + 56.0f);
        if (icon_bg) dc->FillRoundedRectangle(D2D1::RoundedRect(ibox, 12.0f, 12.0f), icon_bg.get());
        draw_lucide_icon(dc, LucideIcon::Upload, cx, ibox.top + 20.0f, 19.0f, st.is_drag_over ? D2D1::ColorF(1, 1, 1, alpha) : muted_fg, 2.0f);

        draw_shelf_text(dc, dwrite, st.is_drag_over ? trw(L"Lepas untuk menyimpan file", L"Release to drop files") : trw(L"Letakkan file di sini", L"Drop files here"), 14.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(er.drop_box.left + 20.0f, ibox.bottom + 8.0f, er.drop_box.right - 20.0f, ibox.bottom + 28.0f), fg, DWRITE_TEXT_ALIGNMENT_CENTER);
        draw_shelf_text(dc, dwrite, trw(L"Seret file dari Explorer untuk disimpan sementara atau kirim ke HP", L"Drag files from Explorer to stash temporarily or transfer to your phone"), 11.0f, DWRITE_FONT_WEIGHT_NORMAL,
            D2D1::RectF(er.drop_box.left + 40.0f, ibox.bottom + 28.0f, er.drop_box.right - 40.0f, ibox.bottom + 46.0f), sub, DWRITE_TEXT_ALIGNMENT_CENTER);

        if (!st.is_drag_over) {
            if (btn_bg && btn_brd) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(er.btn_choose, 14.0f, 14.0f), btn_bg.get());
                dc->DrawRoundedRectangle(D2D1::RoundedRect(er.btn_choose, 14.0f, 14.0f), btn_brd.get(), 1.0f);
                dc->FillRoundedRectangle(D2D1::RoundedRect(er.btn_settings, 14.0f, 14.0f), btn_bg.get());
                dc->DrawRoundedRectangle(D2D1::RoundedRect(er.btn_settings, 14.0f, 14.0f), btn_brd.get(), 1.0f);
            }
            if (blue_bg && blue_brd) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(er.btn_receive, 14.0f, 14.0f), blue_bg.get());
                dc->DrawRoundedRectangle(D2D1::RoundedRect(er.btn_receive, 14.0f, 14.0f), blue_brd.get(), 1.0f);
            }
            draw_shelf_text(dc, dwrite, trw(L"Pilih File", L"Choose Files"), 11.0f, DWRITE_FONT_WEIGHT_MEDIUM, er.btn_choose, fg, DWRITE_TEXT_ALIGNMENT_CENTER);
            draw_lucide_icon(dc, LucideIcon::Smartphone, er.btn_receive.left + 16.0f, (er.btn_receive.top + er.btn_receive.bottom) * 0.5f, 12.0f, blue_txt, 2.0f);
            draw_shelf_text(dc, dwrite, trw(L"Terima dari HP", L"Receive from Phone"), 11.0f, DWRITE_FONT_WEIGHT_MEDIUM,
                D2D1::RectF(er.btn_receive.left + 26.0f, er.btn_receive.top, er.btn_receive.right - 8.0f, er.btn_receive.bottom), blue_txt);
            draw_lucide_icon(dc, LucideIcon::Settings, (er.btn_settings.left + er.btn_settings.right) * 0.5f, (er.btn_settings.top + er.btn_settings.bottom) * 0.5f, 12.5f, sub, 2.0f);
        }
    } else {
        // 3. Filled State (1:1 DropShelfPanel.tsx:735-1091)
        int sel_cnt = shelf_selected_count(st);
        bool all_sel = (sel_cnt == static_cast<int>(st.files.size()));
        ShelfToolbarRects tr = compute_filled_rects(content_rect, sel_cnt);

        winrt::com_ptr<ID2D1SolidColorBrush> pill_bg, pill_brd, blue_br, rose_bg, subtle_bg;
        dc->CreateSolidColorBrush(D2D1::ColorF(ink, ink, ink, 0.07f * alpha), pill_bg.put());
        dc->CreateSolidColorBrush(D2D1::ColorF(ink, ink, ink, (is_light ? 0.14f : 0.09f) * alpha), pill_brd.put());
        dc->CreateSolidColorBrush(blue, blue_br.put());
        dc->CreateSolidColorBrush(D2D1::ColorF(0.96f, 0.25f, 0.37f, 0.13f * alpha), rose_bg.put());
        dc->CreateSolidColorBrush(D2D1::ColorF(ink, ink, ink, 0.05f * alpha), subtle_bg.put());

        // Count pill + selected count
        if (pill_bg && pill_brd) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(tr.count_pill, 11.0f, 11.0f), pill_bg.get());
            dc->DrawRoundedRectangle(D2D1::RoundedRect(tr.count_pill, 11.0f, 11.0f), pill_brd.get(), 1.0f);
        }
        std::wstring cnt_txt = std::to_wstring(st.files.size()) + (is_id_ui() ? L" file" : (st.files.size() == 1 ? L" file" : L" files"));
        draw_shelf_text(dc, dwrite, cnt_txt, 10.5f, DWRITE_FONT_WEIGHT_MEDIUM, tr.count_pill, fg, DWRITE_TEXT_ALIGNMENT_CENTER);
        if (sel_cnt > 0) {
            float sel_right = std::max(tr.count_pill.right + 16.0f, tr.btn_drag_sel.left - 6.0f);
            std::wstring sel_txt = L"\u00B7 " + std::to_wstring(sel_cnt) + trw(L" dipilih", L" sel");
            draw_shelf_text(dc, dwrite, sel_txt, 10.0f, DWRITE_FONT_WEIGHT_MEDIUM,
                D2D1::RectF(tr.count_pill.right + 5.0f, tr.count_pill.top, sel_right, tr.count_pill.bottom), blue);
        }

        // Toolbar buttons
        if (sel_cnt > 0 && blue_br) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(tr.btn_drag_sel, 8.0f, 8.0f), blue_br.get());
            draw_lucide_icon(dc, LucideIcon::GripHorizontal, tr.btn_drag_sel.left + 13.0f, (tr.btn_drag_sel.top + tr.btn_drag_sel.bottom) * 0.5f, 12.0f, D2D1::ColorF(1, 1, 1, alpha), 2.0f);
            draw_shelf_text(dc, dwrite, std::wstring(trw(L"Seret (", L"Drag (")) + std::to_wstring(sel_cnt) + L")", 10.5f, DWRITE_FONT_WEIGHT_MEDIUM,
                D2D1::RectF(tr.btn_drag_sel.left + 24.0f, tr.btn_drag_sel.top, tr.btn_drag_sel.right - 6.0f, tr.btn_drag_sel.bottom), D2D1::ColorF(1, 1, 1, alpha));
        }

        if (blue_br) dc->FillRoundedRectangle(D2D1::RoundedRect(tr.btn_send, 8.0f, 8.0f), blue_br.get());
        draw_lucide_icon(dc, LucideIcon::Smartphone, tr.btn_send.left + 13.0f, (tr.btn_send.top + tr.btn_send.bottom) * 0.5f, 12.0f, D2D1::ColorF(1, 1, 1, alpha), 2.1f);
        std::wstring send_lbl = sel_cnt > 0 ? (std::wstring(trw(L"Kirim (", L"Send (")) + std::to_wstring(sel_cnt) + L")") : std::wstring(trw(L"Kirim ke HP", L"Send to Phone"));
        draw_shelf_text(dc, dwrite, send_lbl, 10.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(tr.btn_send.left + 23.0f, tr.btn_send.top, tr.btn_send.right - 6.0f, tr.btn_send.bottom), D2D1::ColorF(1, 1, 1, alpha));

        if (subtle_bg && pill_brd) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(tr.btn_receive, 8.0f, 8.0f), subtle_bg.get());
            dc->DrawRoundedRectangle(D2D1::RoundedRect(tr.btn_receive, 8.0f, 8.0f), pill_brd.get(), 1.0f);
            dc->FillRoundedRectangle(D2D1::RoundedRect(tr.btn_select_all, 8.0f, 8.0f), subtle_bg.get());
            dc->FillRoundedRectangle(D2D1::RoundedRect(tr.btn_settings, 8.0f, 8.0f), subtle_bg.get());
        }
        draw_lucide_icon(dc, LucideIcon::Smartphone, tr.btn_receive.left + 13.0f, (tr.btn_receive.top + tr.btn_receive.bottom) * 0.5f, 12.0f, fg, 1.9f);
        draw_shelf_text(dc, dwrite, trw(L"Terima", L"Receive"), 10.0f, DWRITE_FONT_WEIGHT_MEDIUM,
            D2D1::RectF(tr.btn_receive.left + 22.0f, tr.btn_receive.top, tr.btn_receive.right - 4.0f, tr.btn_receive.bottom), fg);
        draw_shelf_text(dc, dwrite, all_sel ? trw(L"Batal", L"Deselect") : trw(L"Semua", L"Select All"), 10.0f, DWRITE_FONT_WEIGHT_MEDIUM, tr.btn_select_all, muted_fg, DWRITE_TEXT_ALIGNMENT_CENTER);

        if (rose_bg) dc->FillRoundedRectangle(D2D1::RoundedRect(tr.btn_clear, 8.0f, 8.0f), rose_bg.get());
        draw_lucide_icon(dc, LucideIcon::Trash2, tr.btn_clear.left + 11.0f, (tr.btn_clear.top + tr.btn_clear.bottom) * 0.5f, 11.5f, rose, 2.0f);
        draw_shelf_text(dc, dwrite, (sel_cnt > 0 && !all_sel) ? (std::wstring(trw(L"Hps (", L"Del (")) + std::to_wstring(sel_cnt) + L")") : std::wstring(trw(L"Hapus", L"Clear")),
            10.0f, DWRITE_FONT_WEIGHT_MEDIUM,
            D2D1::RectF(tr.btn_clear.left + 20.0f, tr.btn_clear.top, tr.btn_clear.right - 4.0f, tr.btn_clear.bottom), rose);
        draw_lucide_icon(dc, LucideIcon::Settings, (tr.btn_settings.left + tr.btn_settings.right) * 0.5f, (tr.btn_settings.top + tr.btn_settings.bottom) * 0.5f, 12.5f, muted_fg, 2.0f);

        // Horizontal File Cards Row (clipped)
        dc->PushAxisAlignedClip(tr.row_clip, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        const float card_w = 138.0f;
        const float box_h = 94.0f;
        const float gap = 10.0f;
        float x = tr.row_clip.left - st.scroll_x;
        float y = tr.row_clip.top;

        winrt::com_ptr<ID2D1SolidColorBrush> card_bg, card_brd, sel_bg, badge_bg, dark_pill, em_bg;
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(1, 1, 1, 0.56f * alpha) : D2D1::ColorF(0.06f, 0.07f, 0.10f, 0.34f * alpha), card_bg.put());
        dc->CreateSolidColorBrush(D2D1::ColorF(ink, ink, ink, (is_light ? 0.14f : 0.14f) * alpha), card_brd.put());
        dc->CreateSolidColorBrush(D2D1::ColorF(0.22f, 0.51f, 0.96f, 0.09f * alpha), sel_bg.put());
        dc->CreateSolidColorBrush(D2D1::ColorF(ink, ink, ink, 0.08f * alpha), badge_bg.put());
        dc->CreateSolidColorBrush(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.72f * alpha), dark_pill.put());
        dc->CreateSolidColorBrush(D2D1::ColorF(0.20f, 0.83f, 0.60f, 0.18f * alpha), em_bg.put());

        uint64_t now_ms = GetTickCount64();
        for (const auto& f : st.files) {
            D2D1_RECT_F box = D2D1::RectF(x, y, x + card_w, y + box_h);
            bool card_hov = (inter.hovered_file_id == f.id);
            if (f.selected && sel_bg && blue_br) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(box, 14.0f, 14.0f), sel_bg.get());
                dc->DrawRoundedRectangle(D2D1::RoundedRect(box, 14.0f, 14.0f), blue_br.get(), 2.0f);
            } else if (card_bg && card_brd) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(box, 14.0f, 14.0f), card_bg.get());
                dc->DrawRoundedRectangle(D2D1::RoundedRect(box, 14.0f, 14.0f), card_brd.get(), 1.0f);
            }

            FileIconSpec spec = get_file_icon_spec(f.ext, is_light, alpha);
            draw_lucide_icon(dc, spec.icon, x + card_w * 0.5f, y + box_h * 0.5f, 28.0f, spec.color, 1.8f);

            // Top-Left Selection Circle (visible when selected or hovered)
            if (f.selected || card_hov) {
                float sx = x + 15.0f;
                float sy = y + 15.0f;
                if (f.selected && blue_br) {
                    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(sx, sy), 9.0f, 9.0f), blue_br.get());
                    draw_lucide_icon(dc, LucideIcon::Check, sx, sy, 10.0f, D2D1::ColorF(1, 1, 1, alpha), 2.8f);
                } else if (dark_pill && card_brd) {
                    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(sx, sy), 9.0f, 9.0f), dark_pill.get());
                    dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(sx, sy), 9.0f, 9.0f), card_brd.get(), 1.2f);
                }
            }

            // Top-Right 3 Hover Action Circles: [Smartphone] [ExternalLink] [X]
            if (card_hov && dark_pill) {
                const LucideIcon acts[3] = { LucideIcon::Smartphone, LucideIcon::ExternalLink, LucideIcon::X };
                float ax = x + card_w - 15.0f;
                for (int i = 2; i >= 0; --i) {
                    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(ax, y + 15.0f), 9.0f, 9.0f), dark_pill.get());
                    draw_lucide_icon(dc, acts[i], ax, y + 15.0f, 9.5f, D2D1::ColorF(1, 1, 1, alpha), 2.1f);
                    ax -= 21.0f;
                }
            }

            // Copied Overlay
            if (st.copied_file_id == f.id && now_ms < st.copied_until_ms) {
                winrt::com_ptr<ID2D1SolidColorBrush> ov;
                dc->CreateSolidColorBrush(D2D1::ColorF(0, 0, 0, 0.85f * alpha), ov.put());
                if (ov) dc->FillRoundedRectangle(D2D1::RoundedRect(box, 14.0f, 14.0f), ov.get());
                draw_lucide_icon(dc, LucideIcon::Check, x + card_w * 0.5f, y + box_h * 0.5f - 8.0f, 15.0f, D2D1::ColorF(0.075f, 1.0f, 0.0f, alpha), 2.8f);
                draw_shelf_text(dc, dwrite, trw(L"Disalin", L"Copied"), 10.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                    D2D1::RectF(x, y + box_h * 0.5f + 4.0f, x + card_w, y + box_h * 0.5f + 20.0f), D2D1::ColorF(1, 1, 1, alpha), DWRITE_TEXT_ALIGNMENT_CENTER);
            }

            // Filename + Metadata Row
            draw_shelf_text(dc, dwrite, to_wide(f.name), 11.2f, DWRITE_FONT_WEIGHT_MEDIUM,
                D2D1::RectF(x + 2.0f, y + box_h + 4.0f, x + card_w - 2.0f, y + box_h + 19.0f), fg);

            std::string ext_up = f.ext.empty() ? "FILE" : to_upper_ascii(f.ext);
            float ext_w = std::max(24.0f, static_cast<float>(ext_up.size()) * 6.2f + 8.0f);
            D2D1_RECT_F ext_rc = D2D1::RectF(x + 2.0f, y + box_h + 21.0f, x + 2.0f + ext_w, y + box_h + 34.0f);
            if (badge_bg) dc->FillRoundedRectangle(D2D1::RoundedRect(ext_rc, 4.0f, 4.0f), badge_bg.get());
            draw_shelf_text(dc, dwrite, to_wide(ext_up), 8.2f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ext_rc, muted_fg, DWRITE_TEXT_ALIGNMENT_CENTER);

            std::wstring meta_txt = to_wide(f.size_formatted);
            if (f.from_phone) meta_txt += trw(L" \u00B7 HP", L" \u00B7 Phone");
            draw_shelf_text(dc, dwrite, meta_txt, 9.5f, DWRITE_FONT_WEIGHT_NORMAL,
                D2D1::RectF(ext_rc.right + 5.0f, y + box_h + 20.0f, x + card_w - (f.is_new ? 30.0f : 2.0f), y + box_h + 35.0f), sub);
            if (f.is_new && em_bg) {
                D2D1_RECT_F nrc = D2D1::RectF(x + card_w - 28.0f, y + box_h + 21.0f, x + card_w - 2.0f, y + box_h + 34.0f);
                dc->FillRoundedRectangle(D2D1::RoundedRect(nrc, 4.0f, 4.0f), em_bg.get());
                draw_shelf_text(dc, dwrite, trw(L"BARU", L"NEW"), 7.8f, DWRITE_FONT_WEIGHT_SEMI_BOLD, nrc, emerald, DWRITE_TEXT_ALIGNMENT_CENTER);
            }

            x += card_w + gap;
        }

        // Dashed "+ Add files" card at the end of the row
        D2D1_RECT_F add_box = D2D1::RectF(x, y, x + card_w, y + box_h);
        winrt::com_ptr<ID2D1StrokeStyle> dashed;
        winrt::com_ptr<ID2D1Factory> factory;
        dc->GetFactory(factory.put());
        if (factory) {
            D2D1_STROKE_STYLE_PROPERTIES props = D2D1::StrokeStyleProperties();
            props.dashStyle = D2D1_DASH_STYLE_DASH;
            factory->CreateStrokeStyle(props, nullptr, 0, dashed.put());
        }
        winrt::com_ptr<ID2D1SolidColorBrush> add_brd, add_circ;
        dc->CreateSolidColorBrush(D2D1::ColorF(ink, ink, ink, (inter.hovered == NotchShelfHitZone::AddFilesCard ? 0.30f : 0.16f) * alpha), add_brd.put());
        dc->CreateSolidColorBrush(D2D1::ColorF(ink, ink, ink, 0.06f * alpha), add_circ.put());
        if (add_brd) dc->DrawRoundedRectangle(D2D1::RoundedRect(add_box, 14.0f, 14.0f), add_brd.get(), 1.2f, dashed.get());
        if (add_circ) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x + card_w * 0.5f, y + 36.0f), 14.0f, 14.0f), add_circ.get());
        draw_lucide_icon(dc, LucideIcon::Plus, x + card_w * 0.5f, y + 36.0f, 14.0f, sub, 2.2f);
        draw_shelf_text(dc, dwrite, trw(L"Seret atau pilih file", L"Drag or add files"), 10.5f, DWRITE_FONT_WEIGHT_MEDIUM,
            D2D1::RectF(x + 8.0f, y + 54.0f, x + card_w - 8.0f, y + 72.0f), sub, DWRITE_TEXT_ALIGNMENT_CENTER);

        dc->PopAxisAlignedClip();

        // Floating scroll chevrons when overflowed
        float total_w = static_cast<float>(st.files.size() + 1) * (card_w + gap) - gap;
        float visible_w = tr.row_clip.right - tr.row_clip.left;
        bool can_l = st.scroll_x > 6.0f;
        bool can_r = (st.scroll_x + visible_w) < (total_w - 6.0f);
        if (can_l && dark_pill && card_brd) {
            float cx = (tr.scroll_left.left + tr.scroll_left.right) * 0.5f;
            float cy = (tr.scroll_left.top + tr.scroll_left.bottom) * 0.5f;
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 14.0f, 14.0f), dark_pill.get());
            dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 14.0f, 14.0f), card_brd.get(), 1.0f);
            draw_lucide_icon(dc, LucideIcon::ChevronLeft, cx, cy, 14.0f, D2D1::ColorF(1, 1, 1, alpha), 2.2f);
        }
        if (can_r && dark_pill && card_brd) {
            float cx = (tr.scroll_right.left + tr.scroll_right.right) * 0.5f;
            float cy = (tr.scroll_right.top + tr.scroll_right.bottom) * 0.5f;
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 14.0f, 14.0f), dark_pill.get());
            dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 14.0f, 14.0f), card_brd.get(), 1.0f);
            draw_lucide_icon(dc, LucideIcon::ChevronRight, cx, cy, 14.0f, D2D1::ColorF(1, 1, 1, alpha), 2.2f);
        }
    }

    // 4. Transfer Modal Overlay (Send / Receive Phone QR)
    if (st.transfer_mode != NotchShelfTransferMode::Idle) {
        TransferModalRects mr = compute_transfer_rects(content_rect);
        winrt::com_ptr<ID2D1SolidColorBrush> ov_bg, ov_brd, pill_bg, blue_br, rose_bg;
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(1, 1, 1, 0.88f * alpha) : D2D1::ColorF(0.06f, 0.07f, 0.10f, 0.82f * alpha), ov_bg.put());
        dc->CreateSolidColorBrush(D2D1::ColorF(ink, ink, ink, (is_light ? 0.14f : 0.10f) * alpha), ov_brd.put());
        dc->CreateSolidColorBrush(D2D1::ColorF(ink, ink, ink, 0.08f * alpha), pill_bg.put());
        dc->CreateSolidColorBrush(blue, blue_br.put());
        dc->CreateSolidColorBrush(D2D1::ColorF(0.96f, 0.25f, 0.37f, 0.14f * alpha), rose_bg.put());

        if (ov_bg && ov_brd) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(mr.panel, 16.0f, 16.0f), ov_bg.get());
            dc->DrawRoundedRectangle(D2D1::RoundedRect(mr.panel, 16.0f, 16.0f), ov_brd.get(), 1.0f);
        }
        float bcx = (mr.btn_back.left + mr.btn_back.right) * 0.5f;
        float bcy = (mr.btn_back.top + mr.btn_back.bottom) * 0.5f;
        if (pill_bg) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(bcx, bcy), 12.0f, 12.0f), pill_bg.get());
        draw_lucide_icon(dc, LucideIcon::ChevronLeft, bcx, bcy, 13.0f, fg, 2.2f);

        bool is_send = (st.transfer_mode == NotchShelfTransferMode::Send);
        draw_shelf_text(dc, dwrite, is_send ? trw(L"Kirim ke HP", L"Send to Phone") : trw(L"Terima dari HP", L"Receive from Phone"), 13.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(mr.btn_back.right + 8.0f, mr.btn_back.top, mr.panel.right - 220.0f, mr.btn_back.bottom), fg);

        int mins = std::max(0, st.transfer_remaining_sec) / 60;
        int secs = std::max(0, st.transfer_remaining_sec) % 60;
        char tbuf[32]{};
        std::snprintf(tbuf, sizeof(tbuf), "%d:%02d", mins, secs);
        std::wstring status_txt = std::wstring(is_send ? trw(L"Menunggu HP \u00B7 ", L"Waiting for phone \u00B7 ") : trw(L"Penerimaan aktif \u00B7 ", L"Receive active \u00B7 ")) + to_wide(tbuf);
        D2D1_RECT_F sp_rc = D2D1::RectF(mr.panel.right - 210.0f, mr.btn_back.top + 1.0f, mr.panel.right - 12.0f, mr.btn_back.bottom - 1.0f);
        if (pill_bg && ov_brd) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(sp_rc, 11.0f, 11.0f), pill_bg.get());
            dc->DrawRoundedRectangle(D2D1::RoundedRect(sp_rc, 11.0f, 11.0f), ov_brd.get(), 1.0f);
        }
        draw_shelf_text(dc, dwrite, status_txt, 10.0f, DWRITE_FONT_WEIGHT_MEDIUM, sp_rc, fg, DWRITE_TEXT_ALIGNMENT_CENTER);

        draw_qr_matrix(dc, mr.qr_box, st.transfer_qr_size, st.transfer_qr_bits, alpha);

        float rx = mr.qr_box.right + 18.0f;
        float rright = mr.panel.right - 18.0f;
        draw_shelf_text(dc, dwrite, trw(L"1. Hubungkan HP ke jaringan Wi-Fi yang sama", L"1. Connect phone to the same Wi-Fi network"), 11.0f, DWRITE_FONT_WEIGHT_NORMAL,
            D2D1::RectF(rx, mr.qr_box.top + 4.0f, rright, mr.qr_box.top + 22.0f), fg);
        draw_shelf_text(dc, dwrite, is_send ? trw(L"2. Pindai kode QR untuk mengunduh file", L"2. Scan QR code to download stashed files") : trw(L"2. Pindai kode QR untuk mengunggah file dari HP", L"2. Scan QR code to upload files from phone"),
            11.0f, DWRITE_FONT_WEIGHT_NORMAL,
            D2D1::RectF(rx, mr.qr_box.top + 26.0f, rright, mr.qr_box.top + 44.0f), fg);

        D2D1_RECT_F url_rc = D2D1::RectF(rx, mr.btn_copy_url.top, mr.btn_copy_url.left - 8.0f, mr.btn_copy_url.bottom);
        if (pill_bg) dc->FillRoundedRectangle(D2D1::RoundedRect(url_rc, 8.0f, 8.0f), pill_bg.get());
        std::string url_disp = st.transfer_url.empty()
            ? tr("Menyiapkan tautan LAN...", "Starting LAN server...")
            : st.transfer_url;
        draw_shelf_text(dc, dwrite, to_wide(url_disp), 10.0f, DWRITE_FONT_WEIGHT_NORMAL,
            D2D1::RectF(url_rc.left + 8.0f, url_rc.top, url_rc.right - 8.0f, url_rc.bottom), sub);

        if (blue_br) dc->FillRoundedRectangle(D2D1::RoundedRect(mr.btn_copy_url, 8.0f, 8.0f), blue_br.get());
        draw_shelf_text(dc, dwrite, st.link_copied ? trw(L"Disalin", L"Copied") : trw(L"Salin Link", L"Copy Link"), 10.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            mr.btn_copy_url, D2D1::ColorF(1, 1, 1, alpha), DWRITE_TEXT_ALIGNMENT_CENTER);

        if (rose_bg) dc->FillRoundedRectangle(D2D1::RoundedRect(mr.btn_cancel, 8.0f, 8.0f), rose_bg.get());
        draw_shelf_text(dc, dwrite, trw(L"Batalkan Sesi", L"Cancel Session"), 10.5f, DWRITE_FONT_WEIGHT_MEDIUM, mr.btn_cancel, rose, DWRITE_TEXT_ALIGNMENT_CENTER);
    }
}

NotchShelfHitResult hit_test_notch_dropshelf_panel(
    const D2D1_RECT_F& content_rect,
    const NotchDropShelfState& st,
    float x_dip,
    float y_dip
) {
    if (st.transfer_mode != NotchShelfTransferMode::Idle) {
        TransferModalRects mr = compute_transfer_rects(content_rect);
        if (pt_in_rect(mr.btn_back, x_dip, y_dip)) return { NotchShelfHitZone::TransferBackBtn, -1 };
        if (pt_in_rect(mr.btn_copy_url, x_dip, y_dip)) return { NotchShelfHitZone::TransferCopyUrlBtn, -1 };
        if (pt_in_rect(mr.btn_cancel, x_dip, y_dip)) return { NotchShelfHitZone::TransferCancelBtn, -1 };
        return {};
    }

    if (st.show_settings) {
        ShelfSettingsRects sr = compute_shelf_settings_rects(content_rect);
        if (pt_in_rect(sr.btn_back, x_dip, y_dip)) return { NotchShelfHitZone::SettingsBackBtn, -1 };
        if (pt_in_rect(sr.auto_remove_row, x_dip, y_dip)) return { NotchShelfHitZone::SettingsAutoRemoveToggle, -1 };
        if (pt_in_rect(sr.btn_open_folder, x_dip, y_dip)) return { NotchShelfHitZone::SettingsOpenFolderBtn, -1 };
        if (pt_in_rect(sr.btn_clear_cache, x_dip, y_dip)) return { NotchShelfHitZone::SettingsClearCacheBtn, -1 };
        return {};
    }

    if (st.files.empty()) {
        EmptyRects er = compute_empty_rects(content_rect);
        if (pt_in_rect(er.btn_choose, x_dip, y_dip)) return { NotchShelfHitZone::EmptyChooseFiles, -1 };
        if (pt_in_rect(er.btn_receive, x_dip, y_dip)) return { NotchShelfHitZone::EmptyReceivePhone, -1 };
        if (pt_in_rect(er.btn_settings, x_dip, y_dip)) return { NotchShelfHitZone::EmptySettingsBtn, -1 };
        return {};
    }

    int sel_cnt = shelf_selected_count(st);
    ShelfToolbarRects tr = compute_filled_rects(content_rect, sel_cnt);
    if (sel_cnt > 0 && pt_in_rect(tr.btn_drag_sel, x_dip, y_dip)) return { NotchShelfHitZone::ToolbarDragSelected, -1 };
    if (pt_in_rect(tr.btn_send, x_dip, y_dip)) return { NotchShelfHitZone::ToolbarSendPhone, -1 };
    if (pt_in_rect(tr.btn_receive, x_dip, y_dip)) return { NotchShelfHitZone::ToolbarReceivePhone, -1 };
    if (pt_in_rect(tr.btn_select_all, x_dip, y_dip)) return { NotchShelfHitZone::ToolbarSelectAll, -1 };
    if (pt_in_rect(tr.btn_clear, x_dip, y_dip)) return { NotchShelfHitZone::ToolbarDeleteOrClear, -1 };
    if (pt_in_rect(tr.btn_settings, x_dip, y_dip)) return { NotchShelfHitZone::ToolbarSettingsBtn, -1 };

    const float card_w = 138.0f;
    const float box_h = 94.0f;
    const float gap = 10.0f;
    float total_w = static_cast<float>(st.files.size() + 1) * (card_w + gap) - gap;
    float visible_w = tr.row_clip.right - tr.row_clip.left;
    if (st.scroll_x > 6.0f && pt_in_rect(tr.scroll_left, x_dip, y_dip)) return { NotchShelfHitZone::ScrollLeftBtn, -1 };
    if ((st.scroll_x + visible_w) < (total_w - 6.0f) && pt_in_rect(tr.scroll_right, x_dip, y_dip)) return { NotchShelfHitZone::ScrollRightBtn, -1 };

    if (pt_in_rect(tr.row_clip, x_dip, y_dip)) {
        float x = tr.row_clip.left - st.scroll_x;
        float y = tr.row_clip.top;
        for (const auto& f : st.files) {
            D2D1_RECT_F full_card = D2D1::RectF(x, y, x + card_w, y + box_h + 36.0f);
            if (pt_in_rect(full_card, x_dip, y_dip)) {
                if (pt_in_rect(D2D1::RectF(x + 4.0f, y + 4.0f, x + 26.0f, y + 26.0f), x_dip, y_dip)) {
                    return { NotchShelfHitZone::FileCardSelectCircle, f.id };
                }
                if (pt_in_rect(D2D1::RectF(x + card_w - 25.0f, y + 4.0f, x + card_w - 4.0f, y + 26.0f), x_dip, y_dip)) {
                    return { NotchShelfHitZone::FileCardRemoveBtn, f.id };
                }
                if (pt_in_rect(D2D1::RectF(x + card_w - 46.0f, y + 4.0f, x + card_w - 25.0f, y + 26.0f), x_dip, y_dip)) {
                    return { NotchShelfHitZone::FileCardExplorerBtn, f.id };
                }
                if (pt_in_rect(D2D1::RectF(x + card_w - 67.0f, y + 4.0f, x + card_w - 46.0f, y + 26.0f), x_dip, y_dip)) {
                    return { NotchShelfHitZone::FileCardSendBtn, f.id };
                }
                return { NotchShelfHitZone::FileCardBody, f.id };
            }
            x += card_w + gap;
        }
        D2D1_RECT_F add_box = D2D1::RectF(x, y, x + card_w, y + box_h);
        if (pt_in_rect(add_box, x_dip, y_dip)) return { NotchShelfHitZone::AddFilesCard, -1 };
    }
    return {};
}

} // namespace gili
