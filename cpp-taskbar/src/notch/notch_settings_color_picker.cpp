#include "notch/notch_settings_color_picker.h"
#include "core/i18n.h"
#include "notch/notch_idle_glyphs.h"
#include "notch/notch_lucide_icons.h"

#include <Windows.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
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

void draw_cp_text(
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
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (SUCCEEDED(dc->CreateSolidColorBrush(color, br.put()))) {
        dc->DrawText(text.c_str(), static_cast<UINT32>(text.size()), fmt.get(), rect, br.get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
    }
}

// Exact 32 Surface Swatches & 32 Text Swatches from CustomColorPicker.tsx
constexpr const char* kSurfaceSwatches[4][8] = {
    { "#000000", "#0f172a", "#121216", "#1e1b4b", "#064e3b", "#2e1065", "#450a0a", "#083344" },
    { "#1d4ed8", "#7c3aed", "#059669", "#e11d48", "#d97706", "#ea580c", "#0f766e", "#0891b2" },
    { "#f8fafc", "#e2e8f0", "#bae6fd", "#a7f3d0", "#fde68a", "#fbcfe8", "#ddd6fe", "#fed7aa" },
    { "#242426", "#1e3a5f", "#273a2d", "#4b6b94", "#161925", "#d4cdc3", "#362a4a", "#443c33" }
};

constexpr const char* kTextSwatches[4][8] = {
    { "#ffffff", "#f8fafc", "#e2e8f0", "#cbd5e1", "#fef08a", "#fef3c7", "#111114", "#334155" },
    { "#38bdf8", "#4ade80", "#facc15", "#fb7185", "#c084fc", "#fb923c", "#22d3ee", "#a3e635" },
    { "#bae6fd", "#bbf7d0", "#fed7aa", "#fbcfe8", "#e9d5ff", "#cffafe", "#ddd6fe", "#fef9c3" },
    { "#fde047", "#34d399", "#60a5fa", "#fda4af", "#fcd34d", "#2dd4bf", "#a78bfa", "#e0e7ff" }
};

int parse_hex_byte(char hi, char lo) {
    auto val = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
        if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
        return 0;
    };
    return (val(hi) << 4) | val(lo);
}

struct PickerRects {
    D2D1_RECT_F preview_card{};
    D2D1_RECT_F hex_box{};
    D2D1_RECT_F copy_btn{};
    D2D1_RECT_F reset_btn{};
    D2D1_RECT_F hue_slider{};
    D2D1_RECT_F light_slider{};
    D2D1_RECT_F sat_slider{};
    D2D1_RECT_F cat_btns[4]{};
    D2D1_RECT_F swatch_btns[8]{};
};

PickerRects compute_picker_rects(const D2D1_RECT_F& box) {
    PickerRects r{};
    float l = box.left + 12.0f;
    float rt = box.right - 12.0f;
    float y = box.top + 10.0f;

    // 1. Live Miniature Idle Notch Preview (56px)
    r.preview_card = D2D1::RectF(l, y, rt, y + 54.0f);
    y += 62.0f;

    // 2. Color Swatch + Hex Input + Copy + Reset (32px)
    r.reset_btn = D2D1::RectF(rt - 32.0f, y, rt, y + 32.0f);
    r.hex_box = D2D1::RectF(l + 40.0f, y, r.reset_btn.left - 8.0f, y + 32.0f);
    r.copy_btn = D2D1::RectF(r.hex_box.right - 28.0f, y + 2.0f, r.hex_box.right - 2.0f, y + 30.0f);
    y += 40.0f;

    // 3. 3 Interactive HSL Sliders (Hue, Lightness, Saturation)
    r.hue_slider = D2D1::RectF(l, y + 13.0f, rt, y + 25.0f);
    y += 30.0f;
    r.light_slider = D2D1::RectF(l, y + 13.0f, rt, y + 25.0f);
    y += 30.0f;
    r.sat_slider = D2D1::RectF(l, y + 13.0f, rt, y + 25.0f);
    y += 32.0f;

    // 4. Category Pills + 8 Swatch Grid
    float cat_w = (rt - l - 4.0f) / 4.0f;
    for (int i = 0; i < 4; ++i) {
        r.cat_btns[i] = D2D1::RectF(l + 2.0f + cat_w * static_cast<float>(i), y + 2.0f,
            l + 2.0f + cat_w * static_cast<float>(i + 1), y + 24.0f);
    }
    y += 32.0f;
    float sg = 6.0f;
    float sw = (rt - l - sg * 7.0f) / 8.0f;
    for (int i = 0; i < 8; ++i) {
        r.swatch_btns[i] = D2D1::RectF(l + static_cast<float>(i) * (sw + sg), y, l + static_cast<float>(i) * (sw + sg) + sw, y + 28.0f);
    }
    return r;
}

} // namespace

std::string normalize_hex_str(const std::string& raw, const std::string& fallback) {
    std::string hex;
    for (char c : raw) {
        if (std::isxdigit(static_cast<unsigned char>(c))) {
            hex.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
        }
    }
    if (hex.size() == 3) {
        std::string exp;
        for (char c : hex) { exp.push_back(c); exp.push_back(c); }
        return "#" + exp;
    }
    if (hex.size() >= 6) {
        return "#" + hex.substr(0, 6);
    }
    return fallback;
}

D2D1_COLOR_F hex_to_d2d_color(const std::string& hex, float alpha) {
    std::string n = normalize_hex_str(hex, "#0f172a");
    float r = static_cast<float>(parse_hex_byte(n[1], n[2])) / 255.0f;
    float g = static_cast<float>(parse_hex_byte(n[3], n[4])) / 255.0f;
    float b = static_cast<float>(parse_hex_byte(n[5], n[6])) / 255.0f;
    return D2D1::ColorF(r, g, b, alpha);
}

float hex_perceived_luminance(const std::string& hex) {
    D2D1_COLOR_F c = hex_to_d2d_color(hex, 1.0f);
    return 0.299f * c.r + 0.587f * c.g + 0.114f * c.b;
}

HslColor hex_to_hsl_color(const std::string& hex) {
    D2D1_COLOR_F c = hex_to_d2d_color(hex, 1.0f);
    float maxv = std::max({ c.r, c.g, c.b });
    float minv = std::min({ c.r, c.g, c.b });
    float l = (maxv + minv) * 0.5f;
    float h = 0.0f, s = 0.0f;
    if (maxv - minv > 0.0001f) {
        float d = maxv - minv;
        s = (l > 0.5f) ? (d / (2.0f - maxv - minv)) : (d / (maxv + minv));
        if (maxv == c.r) h = (c.g - c.b) / d + (c.g < c.b ? 6.0f : 0.0f);
        else if (maxv == c.g) h = (c.b - c.r) / d + 2.0f;
        else h = (c.r - c.g) / d + 4.0f;
        h *= 60.0f;
    }
    return {
        std::clamp(static_cast<int>(std::round(h)), 0, 360),
        std::clamp(static_cast<int>(std::round(s * 100.0f)), 0, 100),
        std::clamp(static_cast<int>(std::round(l * 100.0f)), 2, 95)
    };
}

std::string hsl_to_hex_color(int h_deg, int s_pct, int l_pct) {
    float h = static_cast<float>((h_deg % 360 + 360) % 360) / 360.0f;
    float s = std::clamp(static_cast<float>(s_pct) / 100.0f, 0.0f, 1.0f);
    float l = std::clamp(static_cast<float>(l_pct) / 100.0f, 0.0f, 1.0f);
    auto hue2rgb = [](float p, float q, float t) {
        if (t < 0.0f) t += 1.0f;
        if (t > 1.0f) t -= 1.0f;
        if (t < 1.0f / 6.0f) return p + (q - p) * 6.0f * t;
        if (t < 0.5f) return q;
        if (t < 2.0f / 3.0f) return p + (q - p) * (2.0f / 3.0f - t) * 6.0f;
        return p;
    };
    float r = l, g = l, b = l;
    if (s > 0.0001f) {
        float q = (l < 0.5f) ? (l * (1.0f + s)) : (l + s - l * s);
        float p = 2.0f * l - q;
        r = hue2rgb(p, q, h + 1.0f / 3.0f);
        g = hue2rgb(p, q, h);
        b = hue2rgb(p, q, h - 1.0f / 3.0f);
    }
    char buf[16]{};
    std::snprintf(buf, sizeof(buf), "#%02x%02x%02x",
        std::clamp(static_cast<int>(std::round(r * 255.0f)), 0, 255),
        std::clamp(static_cast<int>(std::round(g * 255.0f)), 0, 255),
        std::clamp(static_cast<int>(std::round(b * 255.0f)), 0, 255));
    return buf;
}

void settings_apply_hsl_slider(std::string& hex_color, NotchColorPickerState& picker, int channel, float ratio) {
    HslColor hsl = hex_to_hsl_color(hex_color);
    float r = std::clamp(ratio, 0.0f, 1.0f);
    if (channel == 0) hsl.h = static_cast<int>(std::round(r * 360.0f));
    else if (channel == 1) hsl.l = static_cast<int>(std::round(2.0f + r * 93.0f));
    else hsl.s = static_cast<int>(std::round(r * 100.0f));
    hex_color = hsl_to_hex_color(hsl.h, hsl.s, hsl.l);
    picker.hex_draft = hex_color.substr(1);
}

void settings_apply_swatch(std::string& hex_color, NotchColorPickerState& picker, bool is_text_mode, int swatch_idx) {
    int cat = std::clamp(picker.category_idx, 0, 3);
    int sw = std::clamp(swatch_idx, 0, 7);
    hex_color = is_text_mode ? kTextSwatches[cat][sw] : kSurfaceSwatches[cat][sw];
    picker.hex_draft = hex_color.substr(1);
}

void settings_copy_hex_to_clipboard(const std::string& hex_color, NotchColorPickerState& picker, HWND owner_hwnd) {
    std::string norm = normalize_hex_str(hex_color, "#0f172a");
    if (OpenClipboard(owner_hwnd)) {
        EmptyClipboard();
        std::wstring w = to_wide(norm);
        HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, (w.size() + 1) * sizeof(wchar_t));
        if (hg) {
            if (auto* p = static_cast<wchar_t*>(GlobalLock(hg))) {
                std::copy(w.begin(), w.end(), p);
                p[w.size()] = L'\0';
                GlobalUnlock(hg);
                SetClipboardData(CF_UNICODETEXT, hg);
            }
        }
        CloseClipboard();
    }
    picker.copied_until_ms = GetTickCount64() + 1400;
}

void draw_notch_color_picker(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& box,
    const std::string& hex_value,
    const NotchColorPickerState& picker,
    bool is_text_mode,
    const std::string& partner_hex,
    bool is_light,
    float alpha
) {
    if (!dc || !dwrite) return;
    std::string cur_hex = normalize_hex_str(hex_value, is_text_mode ? "#ffffff" : "#0f172a");
    HslColor hsl = hex_to_hsl_color(cur_hex);
    float lum = hex_perceived_luminance(cur_hex);
    bool light_contrast = (lum >= 0.55f);

    PickerRects r = compute_picker_rects(box);
    D2D1_COLOR_F fg = is_light ? D2D1::ColorF(0.08f, 0.09f, 0.12f, alpha) : D2D1::ColorF(0.96f, 0.96f, 0.98f, alpha);
    D2D1_COLOR_F sub = is_light ? D2D1::ColorF(0.42f, 0.44f, 0.49f, alpha) : D2D1::ColorF(0.60f, 0.60f, 0.65f, alpha);
    D2D1_COLOR_F blue = D2D1::ColorF(0.220f, 0.510f, 0.965f, alpha);

    winrt::com_ptr<ID2D1SolidColorBrush> box_bg, box_brd, prev_bg, input_bg, white_br, act_cat, swatch_br, pill_br, badge_bg;
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.025f * alpha) : D2D1::ColorF(1, 1, 1, 0.025f * alpha), box_bg.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.08f * alpha) : D2D1::ColorF(1, 1, 1, 0.085f * alpha), box_brd.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.05f * alpha) : D2D1::ColorF(0.06f, 0.07f, 0.10f, 0.40f * alpha), prev_bg.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.045f * alpha) : D2D1::ColorF(0, 0, 0, 0.42f * alpha), input_bg.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, alpha), white_br.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(1, 1, 1, alpha) : D2D1::ColorF(1, 1, 1, 0.16f * alpha), act_cat.put());
    dc->CreateSolidColorBrush(hex_to_d2d_color(cur_hex, alpha), swatch_br.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.06f * alpha) : D2D1::ColorF(1, 1, 1, 0.08f * alpha), badge_bg.put());

    if (box_bg && box_brd) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(box, 14.0f, 14.0f), box_bg.get());
        dc->DrawRoundedRectangle(D2D1::RoundedRect(box, 14.0f, 14.0f), box_brd.get(), 1.0f);
    }

    // 1. Live Miniature Idle Notch Preview
    if (prev_bg && box_brd) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(r.preview_card, 11.0f, 11.0f), prev_bg.get());
        dc->DrawRoundedRectangle(D2D1::RoundedRect(r.preview_card, 11.0f, 11.0f), box_brd.get(), 1.0f);
    }
    draw_cp_text(dc, dwrite, is_text_mode ? trw(L"Pratinjau Teks Idle", L"Live Idle Text Preview") : trw(L"Pratinjau Notch Idle", L"Live Idle Notch Preview"), 9.8f, DWRITE_FONT_WEIGHT_MEDIUM,
        D2D1::RectF(r.preview_card.left + 10.0f, r.preview_card.top + 3.0f, r.preview_card.left + 170.0f, r.preview_card.top + 17.0f), sub);

    D2D1_RECT_F badge = D2D1::RectF(r.preview_card.right - 120.0f, r.preview_card.top + 4.0f, r.preview_card.right - 8.0f, r.preview_card.top + 18.0f);
    if (badge_bg) dc->FillRoundedRectangle(D2D1::RoundedRect(badge, 7.0f, 7.0f), badge_bg.get());
    std::wstring blbl = is_text_mode ? std::wstring(trw(L"Teks Kustom Aktif", L"Custom Text Active")) : (light_contrast ? std::wstring(trw(L"Teks Gelap Otomatis", L"Auto Dark Text")) : std::wstring(trw(L"Teks Terang Otomatis", L"Auto Light Text")));
    draw_cp_text(dc, dwrite, blbl, 9.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, badge, D2D1::ColorF(0.84f, 0.84f, 0.88f, alpha), DWRITE_TEXT_ALIGNMENT_CENTER);

    std::string mock_bg_hex = is_text_mode ? normalize_hex_str(partner_hex, "#0f172a") : cur_hex;
    D2D1_COLOR_F mock_txt = is_text_mode
        ? hex_to_d2d_color(cur_hex, alpha)
        : (light_contrast ? D2D1::ColorF(0.07f, 0.07f, 0.09f, alpha) : D2D1::ColorF(1, 1, 1, alpha));
    dc->CreateSolidColorBrush(hex_to_d2d_color(mock_bg_hex, alpha), pill_br.put());
    float pcx = (r.preview_card.left + r.preview_card.right) * 0.5f;
    D2D1_RECT_F mock_pill = D2D1::RectF(pcx - 98.0f, r.preview_card.top + 22.0f, pcx + 98.0f, r.preview_card.top + 46.0f);
    if (pill_br) dc->FillRoundedRectangle(D2D1::RoundedRect(mock_pill, 12.0f, 12.0f), pill_br.get());
    if (box_brd) dc->DrawRoundedRectangle(D2D1::RoundedRect(mock_pill, 12.0f, 12.0f), box_brd.get(), 1.0f);
    draw_cp_text(dc, dwrite, trw(L"98%    09:41    Sen, 2 Nov", L"98%    09:41    Mon, Nov 2"), 10.0f, DWRITE_FONT_WEIGHT_BOLD, mock_pill, mock_txt, DWRITE_TEXT_ALIGNMENT_CENTER);

    // 2. Swatch + Hex Input + Copy + Reset
    D2D1_RECT_F sw_rc = D2D1::RectF(box.left + 12.0f, r.hex_box.top, box.left + 44.0f, r.hex_box.bottom);
    if (swatch_br && box_brd) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(sw_rc, 9.0f, 9.0f), swatch_br.get());
        dc->DrawRoundedRectangle(D2D1::RoundedRect(sw_rc, 9.0f, 9.0f), box_brd.get(), 1.0f);
    }
    draw_cp_text(dc, dwrite, L"Aa", 10.8f, DWRITE_FONT_WEIGHT_BOLD, sw_rc,
        light_contrast ? D2D1::ColorF(0, 0, 0, alpha) : D2D1::ColorF(1, 1, 1, alpha), DWRITE_TEXT_ALIGNMENT_CENTER);

    winrt::com_ptr<ID2D1SolidColorBrush> focus_brd;
    dc->CreateSolidColorBrush(blue, focus_brd.put());
    if (input_bg) dc->FillRoundedRectangle(D2D1::RoundedRect(r.hex_box, 9.0f, 9.0f), input_bg.get());
    dc->DrawRoundedRectangle(D2D1::RoundedRect(r.hex_box, 9.0f, 9.0f), picker.hex_focused ? focus_brd.get() : box_brd.get(), 1.0f);
    std::string disp = (picker.hex_focused && !picker.hex_draft.empty()) ? picker.hex_draft : cur_hex.substr(1);
    for (char& c : disp) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    draw_cp_text(dc, dwrite, L"#" + to_wide(disp) + (picker.hex_focused ? L"|" : L""), 11.8f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
        D2D1::RectF(r.hex_box.left + 10.0f, r.hex_box.top, r.copy_btn.left - 4.0f, r.hex_box.bottom), fg);

    bool copied_now = (GetTickCount64() < picker.copied_until_ms);
    draw_lucide_icon(dc, copied_now ? LucideIcon::Check : LucideIcon::Copy,
        (r.copy_btn.left + r.copy_btn.right) * 0.5f, (r.copy_btn.top + r.copy_btn.bottom) * 0.5f, 13.0f,
        copied_now ? D2D1::ColorF(0.20f, 0.83f, 0.60f, alpha) : sub, 2.0f);

    if (input_bg && box_brd) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(r.reset_btn, 9.0f, 9.0f), input_bg.get());
        dc->DrawRoundedRectangle(D2D1::RoundedRect(r.reset_btn, 9.0f, 9.0f), box_brd.get(), 1.0f);
    }
    draw_lucide_icon(dc, LucideIcon::RotateCcw, (r.reset_btn.left + r.reset_btn.right) * 0.5f,
        (r.reset_btn.top + r.reset_btn.bottom) * 0.5f, 13.0f, sub, 2.0f);

    // 3. 3 Interactive Gradient HSL Sliders
    auto draw_grad_slider = [&](const D2D1_RECT_F& trk, const wchar_t* lbl, const std::wstring& val, float ratio,
                                const D2D1_GRADIENT_STOP* stops, UINT32 stop_cnt) {
        draw_cp_text(dc, dwrite, lbl, 10.0f, DWRITE_FONT_WEIGHT_MEDIUM,
            D2D1::RectF(trk.left, trk.top - 13.0f, trk.right - 46.0f, trk.top), sub);
        draw_cp_text(dc, dwrite, val, 10.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(trk.right - 46.0f, trk.top - 13.0f, trk.right, trk.top), sub, DWRITE_TEXT_ALIGNMENT_TRAILING);
        float cy = (trk.top + trk.bottom) * 0.5f;
        D2D1_RECT_F bar = D2D1::RectF(trk.left, cy - 4.0f, trk.right, cy + 4.0f);
        winrt::com_ptr<ID2D1GradientStopCollection> gsc;
        winrt::com_ptr<ID2D1LinearGradientBrush> gbr;
        if (SUCCEEDED(dc->CreateGradientStopCollection(stops, stop_cnt, gsc.put()))) {
            dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(bar.left, cy), D2D1::Point2F(bar.right, cy)), gsc.get(), gbr.put());
        }
        if (gbr) dc->FillRoundedRectangle(D2D1::RoundedRect(bar, 4.0f, 4.0f), gbr.get());
        if (box_brd) dc->DrawRoundedRectangle(D2D1::RoundedRect(bar, 4.0f, 4.0f), box_brd.get(), 1.0f);
        float kx = bar.left + (bar.right - bar.left) * std::clamp(ratio, 0.0f, 1.0f);
        if (white_br) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(kx, cy), 6.2f, 6.2f), white_br.get());
        if (box_brd) dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(kx, cy), 6.2f, 6.2f), box_brd.get(), 1.0f);
    };

    D2D1_GRADIENT_STOP hstops[7] = {
        { 0.00f, D2D1::ColorF(1, 0, 0, alpha) }, { 0.17f, D2D1::ColorF(1, 1, 0, alpha) },
        { 0.33f, D2D1::ColorF(0, 1, 0, alpha) }, { 0.50f, D2D1::ColorF(0, 1, 1, alpha) },
        { 0.67f, D2D1::ColorF(0, 0, 1, alpha) }, { 0.83f, D2D1::ColorF(1, 0, 1, alpha) },
        { 1.00f, D2D1::ColorF(1, 0, 0, alpha) }
    };
    draw_grad_slider(r.hue_slider, trw(L"Spektrum Warna (Hue)", L"Hue Spectrum"), std::to_wstring(hsl.h) + L"\u00B0", static_cast<float>(hsl.h) / 360.0f, hstops, 7);

    D2D1_COLOR_F mid_l = hex_to_d2d_color(hsl_to_hex_color(hsl.h, hsl.s, 50), alpha);
    D2D1_GRADIENT_STOP lstops[3] = {
        { 0.0f, D2D1::ColorF(0, 0, 0, alpha) }, { 0.5f, mid_l }, { 1.0f, D2D1::ColorF(1, 1, 1, alpha) }
    };
    draw_grad_slider(r.light_slider, trw(L"Kecerahan (Lightness)", L"Brightness / Lightness"), std::to_wstring(hsl.l) + L"%", static_cast<float>(hsl.l - 2) / 93.0f, lstops, 3);

    D2D1_COLOR_F sat0 = hex_to_d2d_color(hsl_to_hex_color(hsl.h, 0, hsl.l), alpha);
    D2D1_COLOR_F sat1 = hex_to_d2d_color(hsl_to_hex_color(hsl.h, 100, hsl.l), alpha);
    D2D1_GRADIENT_STOP sstops[2] = { { 0.0f, sat0 }, { 1.0f, sat1 } };
    draw_grad_slider(r.sat_slider, trw(L"Saturasi Warna", L"Color Saturation"), std::to_wstring(hsl.s) + L"%", static_cast<float>(hsl.s) / 100.0f, sstops, 2);

    // 4. 4-Category Template Tabs + 8 Swatches
    D2D1_RECT_F cat_outer = D2D1::RectF(box.left + 12.0f, r.cat_btns[0].top - 2.0f, box.right - 12.0f, r.cat_btns[0].bottom + 2.0f);
    if (input_bg && box_brd) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(cat_outer, 8.0f, 8.0f), input_bg.get());
        dc->DrawRoundedRectangle(D2D1::RoundedRect(cat_outer, 8.0f, 8.0f), box_brd.get(), 1.0f);
    }
    const wchar_t* s_cats[4] = { L"Obsidian", trw(L"Cerah", L"Vibrant"), L"Pastel", trw(L"Perangkat", L"Hardware") };
    const wchar_t* t_cats[4] = { trw(L"Klasik", L"Classic"), L"Neon", L"Pastel", trw(L"Mewah", L"Luxury") };
    int active_cat = std::clamp(picker.category_idx, 0, 3);
    for (int i = 0; i < 4; ++i) {
        bool act = (i == active_cat);
        if (act && act_cat) dc->FillRoundedRectangle(D2D1::RoundedRect(r.cat_btns[i], 6.0f, 6.0f), act_cat.get());
        draw_cp_text(dc, dwrite, is_text_mode ? t_cats[i] : s_cats[i], 10.0f,
            act ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_MEDIUM, r.cat_btns[i], act ? fg : sub, DWRITE_TEXT_ALIGNMENT_CENTER);
    }

    for (int i = 0; i < 8; ++i) {
        const char* sh = is_text_mode ? kTextSwatches[active_cat][i] : kSurfaceSwatches[active_cat][i];
        bool sel = (cur_hex == sh);
        winrt::com_ptr<ID2D1SolidColorBrush> sbr;
        if (SUCCEEDED(dc->CreateSolidColorBrush(hex_to_d2d_color(sh, alpha), sbr.put()))) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(r.swatch_btns[i], 7.0f, 7.0f), sbr.get());
        }
        dc->DrawRoundedRectangle(D2D1::RoundedRect(r.swatch_btns[i], 7.0f, 7.0f), sel ? focus_brd.get() : box_brd.get(), sel ? 1.8f : 1.0f);
        if (sel) {
            bool dark_sw = (hex_perceived_luminance(sh) < 0.5f);
            draw_lucide_icon(dc, LucideIcon::Check, (r.swatch_btns[i].left + r.swatch_btns[i].right) * 0.5f,
                (r.swatch_btns[i].top + r.swatch_btns[i].bottom) * 0.5f, 12.0f,
                dark_sw ? D2D1::ColorF(1, 1, 1, alpha) : D2D1::ColorF(0, 0, 0, alpha), 2.8f);
        }
    }
}

NotchSettingsHitResult hit_test_notch_color_picker(const D2D1_RECT_F& box, bool is_text_mode, float x, float y) {
    if (!pt_in_rect(box, x, y)) return {};
    PickerRects r = compute_picker_rects(box);

    if (pt_in_rect(r.copy_btn, x, y)) return { NotchSettingsHitZone::ColorCopyBtn, -1, is_text_mode, 0.0f };
    if (pt_in_rect(r.hex_box, x, y)) return { NotchSettingsHitZone::ColorHexInput, -1, is_text_mode, 0.0f };
    if (pt_in_rect(r.reset_btn, x, y)) return { NotchSettingsHitZone::ColorResetBtn, -1, is_text_mode, 0.0f };

    auto hit_s = [&](const D2D1_RECT_F& trk, NotchSettingsHitZone z) -> NotchSettingsHitResult {
        D2D1_RECT_F exp = D2D1::RectF(trk.left - 4.0f, trk.top - 4.0f, trk.right + 4.0f, trk.bottom + 4.0f);
        if (!pt_in_rect(exp, x, y)) return {};
        float ratio = std::clamp((x - trk.left) / std::max(1.0f, trk.right - trk.left), 0.0f, 1.0f);
        return { z, -1, is_text_mode, ratio };
    };
    if (auto h = hit_s(r.hue_slider, NotchSettingsHitZone::ColorHueSlider); h.zone != NotchSettingsHitZone::None) return h;
    if (auto h = hit_s(r.light_slider, NotchSettingsHitZone::ColorLightnessSlider); h.zone != NotchSettingsHitZone::None) return h;
    if (auto h = hit_s(r.sat_slider, NotchSettingsHitZone::ColorSaturationSlider); h.zone != NotchSettingsHitZone::None) return h;

    for (int i = 0; i < 4; ++i) {
        if (pt_in_rect(r.cat_btns[i], x, y)) return { NotchSettingsHitZone::ColorCategoryBtn, i, is_text_mode, 0.0f };
    }
    for (int i = 0; i < 8; ++i) {
        if (pt_in_rect(r.swatch_btns[i], x, y)) return { NotchSettingsHitZone::ColorSwatchBtn, i, is_text_mode, 0.0f };
    }
    return {};
}

} // namespace gili
