#include "notch/notch_volume_mixer_panel.h"
#include "core/i18n.h"
#include "notch/notch_app_logos.h"
#include "notch/notch_idle_glyphs.h"
#include "notch/notch_lucide_icons.h"

#include <Windows.h>
#include <algorithm>
#include <cmath>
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

void draw_mix_text(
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

LucideIcon icon_for_device(NotchAudioDeviceType t) {
    switch (t) {
        case NotchAudioDeviceType::Headphones: return LucideIcon::Headphones;
        case NotchAudioDeviceType::Bluetooth:  return LucideIcon::Bluetooth;
        case NotchAudioDeviceType::Display:    return LucideIcon::Tv;
        case NotchAudioDeviceType::Microphone: return LucideIcon::Mic;
        default:                               return LucideIcon::Speaker;
    }
}

struct MixerRects {
    D2D1_RECT_F master_capsule{};
    D2D1_RECT_F output_card{};
    D2D1_RECT_F apps_box{};
    float slider_left = 0.0f;
    float slider_right = 0.0f;
};

MixerRects compute_mixer_rects(const D2D1_RECT_F& cr) {
    MixerRects r{};
    float l = cr.left + 22.0f;
    float rt = cr.right - 22.0f;
    float top = cr.top + 4.0f;
    float bot = cr.bottom - 5.0f;

    r.master_capsule = D2D1::RectF(l, top, l + 46.0f, bot);
    float rl = r.master_capsule.right + 14.0f;
    r.output_card = D2D1::RectF(rl, top + 16.0f, rt, top + 16.0f + 38.0f);
    r.apps_box = D2D1::RectF(rl, r.output_card.bottom + 21.0f, rt, bot);
    r.slider_left = r.apps_box.left + 12.0f + 28.0f + 10.0f;
    r.slider_right = r.apps_box.right - 12.0f;
    return r;
}

struct OutputRects {
    D2D1_RECT_F btn_back{};
    D2D1_RECT_F tab_pill{};
    D2D1_RECT_F tab_output{};
    D2D1_RECT_F tab_input{};
    D2D1_RECT_F grid_area{};
    D2D1_RECT_F bottom_bar{};
    D2D1_RECT_F bottom_icon_btn{};
    D2D1_RECT_F bottom_slider{};
    D2D1_RECT_F btn_test{};
};

OutputRects compute_output_rects(const D2D1_RECT_F& cr) {
    OutputRects r{};
    float l = cr.left + 22.0f;
    float rt = cr.right - 22.0f;
    float top = cr.top + 3.0f;
    float bot = cr.bottom - 4.0f;

    r.btn_back = D2D1::RectF(l, top, l + 28.0f, top + 28.0f);
    float cx = (l + rt) * 0.5f;
    float pw = 172.0f;
    r.tab_pill = D2D1::RectF(cx - pw * 0.5f, top + 1.0f, cx + pw * 0.5f, top + 27.0f);
    r.tab_output = D2D1::RectF(r.tab_pill.left + 2.0f, r.tab_pill.top + 2.0f, cx - 1.0f, r.tab_pill.bottom - 2.0f);
    r.tab_input = D2D1::RectF(cx + 1.0f, r.tab_pill.top + 2.0f, r.tab_pill.right - 2.0f, r.tab_pill.bottom - 2.0f);
    r.bottom_bar = D2D1::RectF(l, bot - 40.0f, rt, bot);
    r.grid_area = D2D1::RectF(l, top + 34.0f, rt, r.bottom_bar.top - 8.0f);
    r.bottom_icon_btn = D2D1::RectF(r.bottom_bar.left + 4.0f, r.bottom_bar.top + 4.0f, r.bottom_bar.left + 34.0f, r.bottom_bar.bottom - 4.0f);
    r.btn_test = D2D1::RectF(r.bottom_bar.right - 96.0f, r.bottom_bar.top + 6.0f, r.bottom_bar.right - 10.0f, r.bottom_bar.bottom - 6.0f);
    r.bottom_slider = D2D1::RectF(r.bottom_bar.left + 38.0f, r.bottom_bar.top + 17.0f, r.btn_test.left - 48.0f, r.bottom_bar.top + 23.0f);
    return r;
}

D2D1_RECT_F output_card_rect(const D2D1_RECT_F& grid, int idx, int total_cards) {
    float gap = 8.0f;
    float w = (grid.right - grid.left - gap * 2.0f) / 3.0f;
    int rows = (total_cards > 3) ? 2 : 1;
    float avail_h = std::max(44.0f, grid.bottom - grid.top);
    float h = (rows == 2) ? std::max(44.0f, (avail_h - gap) * 0.5f) : std::min(76.0f, avail_h);
    int col = idx % 3;
    int row = idx / 3;
    float x = grid.left + static_cast<float>(col) * (w + gap);
    float y = grid.top + static_cast<float>(row) * (h + gap);
    return D2D1::RectF(x, y, x + w, y + h);
}

} // namespace

void populate_demo_volume_mixer_state(NotchVolumeMixerState& st) {
    st.master_volume_pct = 76;
    st.show_output_view = false;
    st.apps_scroll_y = 0.0f;
    st.endpoints = {
        { "spk", "Speakers (Realtek)", "High Definition Audio", NotchAudioDeviceType::Speaker, true },
        { "bt1", "AirPods Pro", "Bluetooth Stereo", NotchAudioDeviceType::Bluetooth, false }
    };
    st.sessions = {
        { 1, "Spotify", "S", D2D1::ColorF(0.114f, 0.725f, 0.329f, 1.0f), 84, false },
        { 2, "Google Chrome", "C", D2D1::ColorF(0.259f, 0.522f, 0.957f, 1.0f), 68, false },
        { 3, "Discord", "D", D2D1::ColorF(0.345f, 0.396f, 0.949f, 1.0f), 50, false },
        { 4, "System Sounds", "W", D2D1::ColorF(0.557f, 0.557f, 0.576f, 1.0f), 35, false }
    };
}

void mixer_select_output_device(NotchVolumeMixerState& st, int endpoint_idx) {
    if (endpoint_idx < 0 || endpoint_idx >= static_cast<int>(st.endpoints.size())) return;
    for (size_t i = 0; i < st.endpoints.size(); ++i) {
        st.endpoints[i].is_default = (static_cast<int>(i) == endpoint_idx);
    }
}

void mixer_select_input_device(NotchVolumeMixerState& st, int endpoint_idx) {
    if (endpoint_idx < 0 || endpoint_idx >= static_cast<int>(st.input_endpoints.size())) return;
    for (size_t i = 0; i < st.input_endpoints.size(); ++i) {
        st.input_endpoints[i].is_default = (static_cast<int>(i) == endpoint_idx);
    }
}

float compute_mixer_master_ratio(const D2D1_RECT_F& content_rect, float y_dip) {
    MixerRects r = compute_mixer_rects(content_rect);
    float h = std::max(1.0f, r.master_capsule.bottom - r.master_capsule.top);
    return std::clamp((r.master_capsule.bottom - y_dip) / h, 0.0f, 1.0f);
}

float compute_mixer_app_ratio(const D2D1_RECT_F& content_rect, float x_dip) {
    MixerRects r = compute_mixer_rects(content_rect);
    return std::clamp((x_dip - r.slider_left) / std::max(1.0f, r.slider_right - r.slider_left), 0.0f, 1.0f);
}

float compute_mixer_output_slider_ratio(const D2D1_RECT_F& content_rect, float x_dip) {
    OutputRects r = compute_output_rects(content_rect);
    return std::clamp((x_dip - r.bottom_slider.left) / std::max(1.0f, r.bottom_slider.right - r.bottom_slider.left), 0.0f, 1.0f);
}

void draw_notch_volume_mixer_panel(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& content_rect,
    const NotchVolumeMixerState& st,
    const NotchMixerInteraction& inter,
    bool is_light,
    float alpha
) {
    if (!dc || !dwrite || alpha <= 0.02f) return;

    D2D1_COLOR_F fg = is_light ? D2D1::ColorF(0.08f, 0.10f, 0.14f, alpha) : D2D1::ColorF(1, 1, 1, alpha);
    D2D1_COLOR_F sub = is_light ? D2D1::ColorF(0.32f, 0.36f, 0.44f, alpha) : D2D1::ColorF(1, 1, 1, 0.72f * alpha);
    D2D1_COLOR_F ios_blue = D2D1::ColorF(0.039f, 0.518f, 1.0f, alpha); // #0a84ff
    D2D1_COLOR_F blue = D2D1::ColorF(0.220f, 0.510f, 0.965f, alpha);   // #3882F6
    D2D1_COLOR_F card_col = is_light ? D2D1::ColorF(0, 0, 0, 0.05f * alpha) : D2D1::ColorF(0.06f, 0.07f, 0.10f, 0.34f * alpha);

    // 1. Audio Output Sub-View (1:1 AudioOutputPanel.tsx)
    if (st.show_output_view) {
        OutputRects orc = compute_output_rects(content_rect);
        winrt::com_ptr<ID2D1SolidColorBrush> back_bg, brd, card_bg, act_bg, blue_br, trk_br, btn_bg;
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.06f * alpha) : D2D1::ColorF(0.06f, 0.07f, 0.10f, 0.36f * alpha), back_bg.put());
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.12f * alpha) : D2D1::ColorF(1, 1, 1, 0.14f * alpha), brd.put());
        dc->CreateSolidColorBrush(card_col, card_bg.put());
        dc->CreateSolidColorBrush(D2D1::ColorF(0.220f, 0.510f, 0.965f, 0.15f * alpha), act_bg.put());
        dc->CreateSolidColorBrush(blue, blue_br.put());
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.14f * alpha) : D2D1::ColorF(1, 1, 1, 0.16f * alpha), trk_br.put());
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, (inter.hovered == NotchMixerHitZone::OutputTestSoundBtn ? 0.12f : 0.06f) * alpha) : D2D1::ColorF(1, 1, 1, (inter.hovered == NotchMixerHitZone::OutputTestSoundBtn ? 0.12f : 0.05f) * alpha), btn_bg.put());

        float bcx = (orc.btn_back.left + orc.btn_back.right) * 0.5f;
        float bcy = (orc.btn_back.top + orc.btn_back.bottom) * 0.5f;
        if (back_bg && brd) {
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(bcx, bcy), 14.0f, 14.0f), back_bg.get());
            dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(bcx, bcy), 14.0f, 14.0f), brd.get(), 1.0f);
        }
        draw_lucide_icon(dc, LucideIcon::ChevronLeft, bcx, bcy, 14.5f, fg, 2.2f);
        // Segmented Output / Input pill switcher
        if (back_bg && brd) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(orc.tab_pill, 13.0f, 13.0f), back_bg.get());
            dc->DrawRoundedRectangle(D2D1::RoundedRect(orc.tab_pill, 13.0f, 13.0f), brd.get(), 1.0f);
        }
        if (blue_br) {
            D2D1_RECT_F active_tab_r = st.device_view_input ? orc.tab_input : orc.tab_output;
            dc->FillRoundedRectangle(D2D1::RoundedRect(active_tab_r, 11.0f, 11.0f), blue_br.get());
        }
        draw_mix_text(dc, dwrite, trw(L"Output", L"Output"), 11.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, orc.tab_output,
            !st.device_view_input ? D2D1::ColorF(1, 1, 1, alpha) : sub, DWRITE_TEXT_ALIGNMENT_CENTER);
        draw_mix_text(dc, dwrite, trw(L"Input Mic", L"Input Mic"), 11.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, orc.tab_input,
            st.device_view_input ? D2D1::ColorF(1, 1, 1, alpha) : sub, DWRITE_TEXT_ALIGNMENT_CENTER);

        if (st.device_view_input) {
            int total_in = std::min(static_cast<int>(st.input_endpoints.size()), 6);
            if (total_in == 0) {
                draw_mix_text(dc, dwrite, trw(L"Tidak ada mikrofon terdeteksi", L"No microphone detected"), 12.0f, DWRITE_FONT_WEIGHT_MEDIUM,
                    orc.grid_area, sub, DWRITE_TEXT_ALIGNMENT_CENTER);
            } else {
                for (int i = 0; i < total_in; ++i) {
                    const auto& ep = st.input_endpoints[static_cast<size_t>(i)];
                    D2D1_RECT_F c = output_card_rect(orc.grid_area, i, total_in);
                    if (ep.is_default && act_bg && blue_br) {
                        dc->FillRoundedRectangle(D2D1::RoundedRect(c, 14.0f, 14.0f), act_bg.get());
                        dc->DrawRoundedRectangle(D2D1::RoundedRect(c, 14.0f, 14.0f), blue_br.get(), 1.2f);
                    } else if (card_bg && brd) {
                        dc->FillRoundedRectangle(D2D1::RoundedRect(c, 14.0f, 14.0f), card_bg.get());
                        dc->DrawRoundedRectangle(D2D1::RoundedRect(c, 14.0f, 14.0f), brd.get(), 1.0f);
                    }
                    if (ep.is_default && blue_br) {
                        dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(c.right - 14.0f, c.top + 14.0f), 8.0f, 8.0f), blue_br.get());
                        draw_lucide_icon(dc, LucideIcon::Check, c.right - 14.0f, c.top + 14.0f, 9.5f, D2D1::ColorF(1, 1, 1, alpha), 2.8f);
                    }
                    D2D1_RECT_F ib = D2D1::RectF(c.left + 10.0f, c.top + 8.0f, c.left + 38.0f, c.top + 36.0f);
                    if (ep.is_default && blue_br) dc->FillRoundedRectangle(D2D1::RoundedRect(ib, 8.0f, 8.0f), blue_br.get());
                    else if (trk_br) dc->FillRoundedRectangle(D2D1::RoundedRect(ib, 8.0f, 8.0f), trk_br.get());
                    draw_lucide_icon(dc, icon_for_device(ep.type), (ib.left + ib.right) * 0.5f, (ib.top + ib.bottom) * 0.5f, 14.5f, D2D1::ColorF(1, 1, 1, alpha), 2.0f);

                    draw_mix_text(dc, dwrite, to_wide(ep.name), 11.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                        D2D1::RectF(c.left + 10.0f, c.bottom - 32.0f, c.right - 10.0f, c.bottom - 17.0f), fg);
                    draw_mix_text(dc, dwrite, to_wide(ep.desc), 9.5f, DWRITE_FONT_WEIGHT_NORMAL,
                        D2D1::RectF(c.left + 10.0f, c.bottom - 17.0f, c.right - 64.0f, c.bottom - 4.0f), sub);
                    draw_mix_text(dc, dwrite, ep.is_default ? trw(L"Utama", L"Default") : trw(L"Tersedia", L"Ready"), 9.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                        D2D1::RectF(c.right - 68.0f, c.bottom - 17.0f, c.right - 10.0f, c.bottom - 4.0f),
                        ep.is_default ? D2D1::ColorF(0.553f, 0.722f, 1.0f, alpha) : D2D1::ColorF(0.290f, 0.871f, 0.502f, alpha),
                        DWRITE_TEXT_ALIGNMENT_TRAILING);
                }
            }

            if (card_bg && brd) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(orc.bottom_bar, 14.0f, 14.0f), card_bg.get());
                dc->DrawRoundedRectangle(D2D1::RoundedRect(orc.bottom_bar, 14.0f, 14.0f), brd.get(), 1.0f);
            }
            float bmy = (orc.bottom_bar.top + orc.bottom_bar.bottom) * 0.5f;
            int eff_mic = st.mic_muted ? 0 : std::clamp(st.mic_volume_pct, 0, 100);
            D2D1_COLOR_F rose_col = D2D1::ColorF(0.96f, 0.25f, 0.37f, alpha);
            draw_lucide_icon(dc, (st.mic_muted || eff_mic == 0) ? LucideIcon::MicOff : LucideIcon::Mic, orc.bottom_bar.left + 20.0f, bmy, 15.0f, st.mic_muted ? rose_col : fg, 2.0f);
            if (trk_br) dc->FillRoundedRectangle(D2D1::RoundedRect(orc.bottom_slider, 3.0f, 3.0f), trk_br.get());
            float fw = (static_cast<float>(eff_mic) / 100.0f) * (orc.bottom_slider.right - orc.bottom_slider.left);
            if (blue_br && fw > 1.0f) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(orc.bottom_slider.left, orc.bottom_slider.top, orc.bottom_slider.left + fw, orc.bottom_slider.bottom), 3.0f, 3.0f), blue_br.get());
            }
            draw_mix_text(dc, dwrite, std::to_wstring(eff_mic) + L"%", 11.5f, DWRITE_FONT_WEIGHT_BOLD,
                D2D1::RectF(orc.bottom_slider.right + 6.0f, orc.bottom_bar.top, orc.btn_test.left - 8.0f, orc.bottom_bar.bottom), st.mic_muted ? rose_col : fg, DWRITE_TEXT_ALIGNMENT_TRAILING);

            winrt::com_ptr<ID2D1SolidColorBrush> mute_bg;
            dc->CreateSolidColorBrush(st.mic_muted ? D2D1::ColorF(0.96f, 0.25f, 0.37f, 0.18f * alpha) : (is_light ? D2D1::ColorF(0, 0, 0, 0.06f * alpha) : D2D1::ColorF(1, 1, 1, 0.06f * alpha)), mute_bg.put());
            if (mute_bg && brd) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(orc.btn_test, 8.0f, 8.0f), mute_bg.get());
                dc->DrawRoundedRectangle(D2D1::RoundedRect(orc.btn_test, 8.0f, 8.0f), brd.get(), 1.0f);
            }
            draw_mix_text(dc, dwrite, st.mic_muted ? trw(L"Buka Mic", L"Unmute Mic") : trw(L"Bisukan Mic", L"Mute Mic"), 10.5f, DWRITE_FONT_WEIGHT_MEDIUM,
                orc.btn_test, st.mic_muted ? rose_col : fg, DWRITE_TEXT_ALIGNMENT_CENTER);
            return;
        }

        // 3-column device cards + Add Bluetooth card (supports up to 5 endpoints in 3x2 grid)
        int total_eps = std::min(static_cast<int>(st.endpoints.size()), 5);
        int total_cards = total_eps + 1;
        for (int i = 0; i < total_eps; ++i) {
            const auto& ep = st.endpoints[static_cast<size_t>(i)];
            D2D1_RECT_F c = output_card_rect(orc.grid_area, i, total_cards);
            if (ep.is_default && act_bg && blue_br) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(c, 14.0f, 14.0f), act_bg.get());
                dc->DrawRoundedRectangle(D2D1::RoundedRect(c, 14.0f, 14.0f), blue_br.get(), 1.2f);
            } else if (card_bg && brd) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(c, 14.0f, 14.0f), card_bg.get());
                dc->DrawRoundedRectangle(D2D1::RoundedRect(c, 14.0f, 14.0f), brd.get(), 1.0f);
            }
            if (ep.is_default && blue_br) {
                dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(c.right - 14.0f, c.top + 14.0f), 8.0f, 8.0f), blue_br.get());
                draw_lucide_icon(dc, LucideIcon::Check, c.right - 14.0f, c.top + 14.0f, 9.5f, D2D1::ColorF(1, 1, 1, alpha), 2.8f);
            }
            D2D1_RECT_F ib = D2D1::RectF(c.left + 10.0f, c.top + 8.0f, c.left + 38.0f, c.top + 36.0f);
            if (ep.is_default && blue_br) dc->FillRoundedRectangle(D2D1::RoundedRect(ib, 8.0f, 8.0f), blue_br.get());
            else if (trk_br) dc->FillRoundedRectangle(D2D1::RoundedRect(ib, 8.0f, 8.0f), trk_br.get());
            draw_lucide_icon(dc, icon_for_device(ep.type), (ib.left + ib.right) * 0.5f, (ib.top + ib.bottom) * 0.5f, 14.5f, D2D1::ColorF(1, 1, 1, alpha), 2.0f);

            draw_mix_text(dc, dwrite, to_wide(ep.name), 11.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                D2D1::RectF(c.left + 10.0f, c.bottom - 32.0f, c.right - 10.0f, c.bottom - 17.0f), fg);
            draw_mix_text(dc, dwrite, to_wide(ep.desc), 9.5f, DWRITE_FONT_WEIGHT_NORMAL,
                D2D1::RectF(c.left + 10.0f, c.bottom - 17.0f, c.right - 64.0f, c.bottom - 4.0f), sub);
            draw_mix_text(dc, dwrite, ep.is_default ? trw(L"Utama", L"Default") : trw(L"Terhubung", L"Connected"), 9.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                D2D1::RectF(c.right - 68.0f, c.bottom - 17.0f, c.right - 10.0f, c.bottom - 4.0f),
                ep.is_default ? D2D1::ColorF(0.553f, 0.722f, 1.0f, alpha) : D2D1::ColorF(0.290f, 0.871f, 0.502f, alpha),
                DWRITE_TEXT_ALIGNMENT_TRAILING);
        }

        // Dashed "+ Add Bluetooth" Card
        D2D1_RECT_F add_c = output_card_rect(orc.grid_area, total_eps, total_cards);
        winrt::com_ptr<ID2D1StrokeStyle> dashed;
        winrt::com_ptr<ID2D1Factory> factory;
        dc->GetFactory(factory.put());
        if (factory) {
            D2D1_STROKE_STYLE_PROPERTIES dp = D2D1::StrokeStyleProperties();
            dp.dashStyle = D2D1_DASH_STYLE_DASH;
            factory->CreateStrokeStyle(dp, nullptr, 0, dashed.put());
        }
        winrt::com_ptr<ID2D1SolidColorBrush> dash_br;
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.18f * alpha) : D2D1::ColorF(1, 1, 1, 0.22f * alpha), dash_br.put());
        if (dash_br) dc->DrawRoundedRectangle(D2D1::RoundedRect(add_c, 14.0f, 14.0f), dash_br.get(), 1.4f, dashed.get());
        float acx = (add_c.left + add_c.right) * 0.5f;
        if (btn_bg) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(acx, add_c.top + 28.0f), 12.0f, 12.0f), btn_bg.get());
        draw_lucide_icon(dc, LucideIcon::Plus, acx, add_c.top + 28.0f, 13.0f, sub, 2.2f);
        draw_mix_text(dc, dwrite, trw(L"Tambah Bluetooth", L"Add Bluetooth"), 10.8f, DWRITE_FONT_WEIGHT_MEDIUM,
            D2D1::RectF(add_c.left + 8.0f, add_c.top + 44.0f, add_c.right - 8.0f, add_c.bottom - 8.0f), sub, DWRITE_TEXT_ALIGNMENT_CENTER);

        // Bottom Active Device Volume Bar & Test Sound
        if (card_bg && brd) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(orc.bottom_bar, 14.0f, 14.0f), card_bg.get());
            dc->DrawRoundedRectangle(D2D1::RoundedRect(orc.bottom_bar, 14.0f, 14.0f), brd.get(), 1.0f);
        }
        float bmy = (orc.bottom_bar.top + orc.bottom_bar.bottom) * 0.5f;
        draw_lucide_icon(dc, LucideIcon::Volume2, orc.bottom_bar.left + 20.0f, bmy, 15.0f, fg, 2.0f);
        if (trk_br) dc->FillRoundedRectangle(D2D1::RoundedRect(orc.bottom_slider, 3.0f, 3.0f), trk_br.get());
        float fw = (static_cast<float>(std::clamp(st.master_volume_pct, 0, 100)) / 100.0f) * (orc.bottom_slider.right - orc.bottom_slider.left);
        if (blue_br && fw > 1.0f) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(orc.bottom_slider.left, orc.bottom_slider.top, orc.bottom_slider.left + fw, orc.bottom_slider.bottom), 3.0f, 3.0f), blue_br.get());
        }
        draw_mix_text(dc, dwrite, std::to_wstring(st.master_volume_pct) + L"%", 11.5f, DWRITE_FONT_WEIGHT_BOLD,
            D2D1::RectF(orc.bottom_slider.right + 6.0f, orc.bottom_bar.top, orc.btn_test.left - 8.0f, orc.bottom_bar.bottom), fg, DWRITE_TEXT_ALIGNMENT_TRAILING);

        if (btn_bg && brd) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(orc.btn_test, 8.0f, 8.0f), btn_bg.get());
            dc->DrawRoundedRectangle(D2D1::RoundedRect(orc.btn_test, 8.0f, 8.0f), brd.get(), 1.0f);
        }
        draw_lucide_icon(dc, LucideIcon::Play, orc.btn_test.left + 15.0f, bmy, 10.5f, fg, 2.0f);
        draw_mix_text(dc, dwrite, trw(L"Tes suara", L"Test sound"), 10.5f, DWRITE_FONT_WEIGHT_MEDIUM,
            D2D1::RectF(orc.btn_test.left + 24.0f, orc.btn_test.top, orc.btn_test.right - 6.0f, orc.btn_test.bottom), fg);
        return;
    }

    // 2. Main Volume Mixer View (1:1 VolumeMixerPanel.tsx)
    MixerRects mr = compute_mixer_rects(content_rect);
    winrt::com_ptr<ID2D1SolidColorBrush> cap_bg, white_br, card_bg, card_hov, brd, ios_blue_br, trk_br, div_br;
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.12f * alpha) : D2D1::ColorF(0.06f, 0.07f, 0.10f, 0.38f * alpha), cap_bg.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.10f, 0.12f, 0.18f, alpha) : D2D1::ColorF(1, 1, 1, 0.92f * alpha), white_br.put());
    dc->CreateSolidColorBrush(card_col, card_bg.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.09f * alpha) : D2D1::ColorF(1, 1, 1, 0.12f * alpha), card_hov.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.12f * alpha) : D2D1::ColorF(1, 1, 1, 0.14f * alpha), brd.put());
    dc->CreateSolidColorBrush(ios_blue, ios_blue_br.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.14f * alpha) : D2D1::ColorF(1, 1, 1, 0.16f * alpha), trk_br.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.10f * alpha) : D2D1::ColorF(1, 1, 1, 0.12f * alpha), div_br.put());

    // Left Column: Vertical iOS Master Volume Capsule (46px wide)
    if (cap_bg) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(mr.master_capsule, 16.0f, 16.0f), cap_bg.get());
    }
    winrt::com_ptr<ID2D1Factory> factory;
    dc->GetFactory(factory.put());
    winrt::com_ptr<ID2D1RoundedRectangleGeometry> cap_geo;
    if (factory && SUCCEEDED(factory->CreateRoundedRectangleGeometry(D2D1::RoundedRect(mr.master_capsule, 16.0f, 16.0f), cap_geo.put()))) {
        dc->PushLayer(D2D1::LayerParameters(D2D1::InfiniteRect(), cap_geo.get()), nullptr);
        float cap_h = mr.master_capsule.bottom - mr.master_capsule.top;
        float fill_h = (static_cast<float>(std::clamp(st.master_volume_pct, 0, 100)) / 100.0f) * cap_h;
        if (white_br && fill_h > 0.5f) {
            dc->FillRectangle(D2D1::RectF(mr.master_capsule.left, mr.master_capsule.bottom - fill_h, mr.master_capsule.right, mr.master_capsule.bottom), white_br.get());
        }
        dc->PopLayer();
    }
    D2D1_COLOR_F cap_inv = is_light ? D2D1::ColorF(1, 1, 1, alpha) : D2D1::ColorF(0.11f, 0.11f, 0.12f, alpha);
    D2D1_COLOR_F top_txt_col = (st.master_volume_pct >= 82) ? cap_inv : fg;
    draw_mix_text(dc, dwrite, std::to_wstring(st.master_volume_pct) + L"%", 11.5f, DWRITE_FONT_WEIGHT_BOLD,
        D2D1::RectF(mr.master_capsule.left, mr.master_capsule.top + 8.0f, mr.master_capsule.right, mr.master_capsule.top + 24.0f),
        top_txt_col, DWRITE_TEXT_ALIGNMENT_CENTER);
    D2D1_COLOR_F bot_ic_col = (st.master_volume_pct >= 20) ? cap_inv : fg;
    draw_lucide_icon(dc, LucideIcon::Volume2,
        (mr.master_capsule.left + mr.master_capsule.right) * 0.5f, mr.master_capsule.bottom - 20.0f, 19.0f, bot_ic_col, 2.3f);

    // Right Column 1: OUTPUT & INPUT Header + Active Output Device Card
    draw_mix_text(dc, dwrite, trw(L"OUTPUT & INPUT AUDIO", L"OUTPUT & INPUT"), 9.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
        D2D1::RectF(mr.output_card.left + 4.0f, mr.output_card.top - 16.0f, mr.output_card.right, mr.output_card.top - 1.0f), sub);
    if (card_bg && brd) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(mr.output_card, 12.0f, 12.0f),
            (inter.hovered == NotchMixerHitZone::OutputCard && card_hov) ? card_hov.get() : card_bg.get());
        dc->DrawRoundedRectangle(D2D1::RoundedRect(mr.output_card, 12.0f, 12.0f), brd.get(), 1.0f);
    }
    NotchAudioDeviceType active_type = NotchAudioDeviceType::Speaker;
    std::string active_name = "Speakers (Realtek Audio)";
    for (const auto& ep : st.endpoints) {
        if (ep.is_default) { active_type = ep.type; active_name = ep.name; break; }
    }
    D2D1_RECT_F ob = D2D1::RectF(mr.output_card.left + 8.0f, mr.output_card.top + 6.0f, mr.output_card.left + 34.0f, mr.output_card.bottom - 6.0f);
    if (ios_blue_br) dc->FillRoundedRectangle(D2D1::RoundedRect(ob, 7.0f, 7.0f), ios_blue_br.get());
    draw_lucide_icon(dc, icon_for_device(active_type), (ob.left + ob.right) * 0.5f, (ob.top + ob.bottom) * 0.5f, 15.0f, D2D1::ColorF(1, 1, 1, alpha), 2.1f);
    draw_mix_text(dc, dwrite, to_wide(active_name), 12.2f, DWRITE_FONT_WEIGHT_MEDIUM,
        D2D1::RectF(ob.right + 10.0f, mr.output_card.top, mr.output_card.right - 28.0f, mr.output_card.bottom), fg);
    draw_lucide_icon(dc, LucideIcon::ChevronRight, mr.output_card.right - 16.0f, (mr.output_card.top + mr.output_card.bottom) * 0.5f, 14.5f, sub, 2.2f);

    // Right Column 2: APPS Header + Scrollable App Mixer List
    draw_mix_text(dc, dwrite, trw(L"APLIKASI", L"APPS"), 9.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
        D2D1::RectF(mr.apps_box.left + 4.0f, mr.apps_box.top - 16.0f, mr.apps_box.left + 120.0f, mr.apps_box.top - 1.0f), sub);
    draw_mix_text(dc, dwrite, std::to_wstring(st.sessions.size()), 9.8f, DWRITE_FONT_WEIGHT_NORMAL,
        D2D1::RectF(mr.apps_box.right - 40.0f, mr.apps_box.top - 16.0f, mr.apps_box.right - 4.0f, mr.apps_box.top - 1.0f),
        D2D1::ColorF(1, 1, 1, 0.42f * alpha), DWRITE_TEXT_ALIGNMENT_TRAILING);

    if (card_bg && brd) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(mr.apps_box, 12.0f, 12.0f), card_bg.get());
        dc->DrawRoundedRectangle(D2D1::RoundedRect(mr.apps_box, 12.0f, 12.0f), brd.get(), 1.0f);
    }

    dc->PushAxisAlignedClip(mr.apps_box, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    if (st.sessions.empty()) {
        float ecy = (mr.apps_box.top + mr.apps_box.bottom) * 0.5f;
        draw_lucide_icon(dc, LucideIcon::Volume2, (mr.apps_box.left + mr.apps_box.right) * 0.5f, ecy - 10.0f, 18.0f, sub, 1.9f);
        draw_mix_text(dc, dwrite, trw(L"Belum ada aplikasi audio aktif", L"No active audio apps"), 11.5f, DWRITE_FONT_WEIGHT_MEDIUM,
            D2D1::RectF(mr.apps_box.left + 8.0f, ecy + 4.0f, mr.apps_box.right - 8.0f, ecy + 22.0f), sub, DWRITE_TEXT_ALIGNMENT_CENTER);
    }
    const float row_h = 42.0f;
    float y = mr.apps_box.top - st.apps_scroll_y;
    for (size_t i = 0; i < st.sessions.size(); ++i) {
        const auto& s = st.sessions[i];
        bool is_muted = s.muted || s.volume_pct <= 0;

        // App icon badge (28x28) — real logo from public/logo/ (1:1 MixerAppIcon.tsx)
        D2D1_RECT_F badge = D2D1::RectF(mr.apps_box.left + 12.0f, y + 7.0f, mr.apps_box.left + 40.0f, y + 35.0f);
        draw_notch_app_logo_box(dc, badge, 8.0f, s.name, "", is_muted, alpha, false);

        // App name + pct / Muted
        draw_mix_text(dc, dwrite, to_wide(s.name), 11.8f, DWRITE_FONT_WEIGHT_MEDIUM,
            D2D1::RectF(mr.slider_left, y + 5.0f, mr.slider_right - 48.0f, y + 20.0f), fg);
        draw_mix_text(dc, dwrite, is_muted ? std::wstring(trw(L"Senyap", L"Muted")) : (std::to_wstring(s.volume_pct) + L"%"), 10.2f,
            is_muted ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_NORMAL,
            D2D1::RectF(mr.slider_right - 52.0f, y + 5.0f, mr.slider_right, y + 20.0f),
            is_muted ? D2D1::ColorF(1.0f, 0.271f, 0.227f, alpha) : sub, DWRITE_TEXT_ALIGNMENT_TRAILING);

        // iOS Slider Track + Active Blue Fill + Circular White Thumb Knob
        float sy = y + 28.0f;
        D2D1_RECT_F trk = D2D1::RectF(mr.slider_left, sy - 1.8f, mr.slider_right, sy + 1.8f);
        if (trk_br) dc->FillRoundedRectangle(D2D1::RoundedRect(trk, 1.8f, 1.8f), trk_br.get());
        float ratio = is_muted ? 0.0f : (static_cast<float>(std::clamp(s.volume_pct, 0, 100)) / 100.0f);
        float knob_x = mr.slider_left + ratio * (mr.slider_right - mr.slider_left);
        if (ios_blue_br && knob_x > mr.slider_left + 1.0f) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(mr.slider_left, sy - 1.8f, knob_x, sy + 1.8f), 1.8f, 1.8f), ios_blue_br.get());
        }
        if (white_br) {
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(knob_x, sy), 7.5f, 7.5f), white_br.get());
        }

        if (i + 1 < st.sessions.size() && div_br) {
            dc->DrawLine(D2D1::Point2F(mr.apps_box.left + 12.0f, y + row_h), D2D1::Point2F(mr.apps_box.right - 12.0f, y + row_h), div_br.get(), 1.0f);
        }
        y += row_h;
    }
    dc->PopAxisAlignedClip();
}

NotchMixerHitResult hit_test_notch_volume_mixer_panel(
    const D2D1_RECT_F& content_rect,
    const NotchVolumeMixerState& st,
    float x_dip,
    float y_dip
) {
    if (st.show_output_view) {
        OutputRects orc = compute_output_rects(content_rect);
        if (pt_in_rect(orc.btn_back, x_dip, y_dip)) return { NotchMixerHitZone::OutputBackBtn, -1, 0.0f };
        if (pt_in_rect(orc.tab_output, x_dip, y_dip)) return { NotchMixerHitZone::DeviceTabOutput, -1, 0.0f };
        if (pt_in_rect(orc.tab_input, x_dip, y_dip)) return { NotchMixerHitZone::DeviceTabInput, -1, 0.0f };
        if (st.device_view_input) {
            if (pt_in_rect(orc.btn_test, x_dip, y_dip) || pt_in_rect(orc.bottom_icon_btn, x_dip, y_dip)) {
                return { NotchMixerHitZone::InputMicMuteBtn, -1, 0.0f };
            }
            D2D1_RECT_F sl_hit = D2D1::RectF(orc.bottom_slider.left - 6.0f, orc.bottom_bar.top, orc.bottom_slider.right + 6.0f, orc.bottom_bar.bottom);
            if (pt_in_rect(sl_hit, x_dip, y_dip)) {
                return { NotchMixerHitZone::OutputBottomSlider, -1, compute_mixer_output_slider_ratio(content_rect, x_dip) };
            }
            int total_in = std::min(static_cast<int>(st.input_endpoints.size()), 6);
            for (int i = 0; i < total_in; ++i) {
                if (pt_in_rect(output_card_rect(orc.grid_area, i, total_in), x_dip, y_dip)) {
                    return { NotchMixerHitZone::InputDeviceCard, i, 0.0f };
                }
            }
            return {};
        }
        if (pt_in_rect(orc.btn_test, x_dip, y_dip)) return { NotchMixerHitZone::OutputTestSoundBtn, -1, 0.0f };
        D2D1_RECT_F sl_hit = D2D1::RectF(orc.bottom_slider.left - 6.0f, orc.bottom_bar.top, orc.bottom_slider.right + 6.0f, orc.bottom_bar.bottom);
        if (pt_in_rect(sl_hit, x_dip, y_dip)) {
            return { NotchMixerHitZone::OutputBottomSlider, -1, compute_mixer_output_slider_ratio(content_rect, x_dip) };
        }
        int total_eps = std::min(static_cast<int>(st.endpoints.size()), 5);
        int total_cards = total_eps + 1;
        for (int i = 0; i < total_eps; ++i) {
            if (pt_in_rect(output_card_rect(orc.grid_area, i, total_cards), x_dip, y_dip)) {
                return { NotchMixerHitZone::OutputDeviceCard, i, 0.0f };
            }
        }
        if (pt_in_rect(output_card_rect(orc.grid_area, total_eps, total_cards), x_dip, y_dip)) {
            return { NotchMixerHitZone::OutputAddBluetoothCard, -1, 0.0f };
        }
        return {};
    }

    MixerRects mr = compute_mixer_rects(content_rect);
    if (pt_in_rect(mr.master_capsule, x_dip, y_dip)) {
        if (y_dip >= mr.master_capsule.bottom - 28.0f) {
            return { NotchMixerHitZone::MasterMuteBtn, -1, 0.0f };
        }
        return { NotchMixerHitZone::MasterCapsule, -1, compute_mixer_master_ratio(content_rect, y_dip) };
    }
    if (pt_in_rect(mr.output_card, x_dip, y_dip)) {
        return { NotchMixerHitZone::OutputCard, -1, 0.0f };
    }
    if (pt_in_rect(mr.apps_box, x_dip, y_dip)) {
        const float row_h = 42.0f;
        float y = mr.apps_box.top - st.apps_scroll_y;
        for (size_t i = 0; i < st.sessions.size(); ++i) {
            if (y_dip >= y && y_dip <= y + row_h) {
                if (x_dip <= mr.apps_box.left + 44.0f) {
                    return { NotchMixerHitZone::AppMuteBadge, static_cast<int>(i), 0.0f };
                }
                return { NotchMixerHitZone::AppSlider, static_cast<int>(i), compute_mixer_app_ratio(content_rect, x_dip) };
            }
            y += row_h;
        }
    }
    return {};
}

} // namespace gili
