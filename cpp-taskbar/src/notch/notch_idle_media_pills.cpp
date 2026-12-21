#include "notch/notch_idle_overlays.h"
#include "core/i18n.h"
#include "notch/notch_geometry.h"
#include "notch/notch_idle_glyphs.h"
#include "notch/notch_idle_styles.h"
#include "notch/notch_lucide_icons.h"
#include "notch/notch_notif_banner.h"

#include <winrt/base.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace gili {

namespace {

constexpr float kPiIdle = 3.14159265358979323846f;
constexpr float kIdleLyricWordSpaceW = 3.8f;
constexpr float kIdleLyricNextScale = 0.74f;
constexpr float kIdleLyricMaxPillW = 620.0f;

std::wstring utf8_to_wide_idle(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return {};
    std::wstring out(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), out.data(), n);
    return out;
}

// Matches draw_notch_lyrics_idle_pill's exact per-word accumulation so pill width never under-measures.
float measure_idle_lyric_line_width(
    IDWriteFactory* dwrite,
    const NotchLyricLine& line,
    float font_size
) {
    if (!dwrite) return 180.0f;
    if (line.is_real_word_timing && !line.words.empty()) {
        float total_w = 0.0f;
        for (size_t i = 0; i < line.words.size(); ++i) {
            total_w += measure_dwrite_text_width(
                dwrite, utf8_to_wide_idle(line.words[i].text), L"Segoe UI", font_size, DWRITE_FONT_WEIGHT_BOLD
            );
            if (i + 1 < line.words.size()) total_w += kIdleLyricWordSpaceW;
        }
        return total_w + 2.0f;
    }
    const std::string& txt = line.text.empty() ? std::string("\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2") : line.text;
    return measure_dwrite_text_width(dwrite, utf8_to_wide_idle(txt), L"Segoe UI", font_size, DWRITE_FONT_WEIGHT_BOLD);
}

void draw_rounded_cover_art(
    ID2D1DeviceContext* dc,
    const D2D1_RECT_F& rc,
    float radius,
    ID2D1Bitmap1* cover_bitmap,
    float alpha
) {
    bool drew = false;
    if (cover_bitmap) {
        D2D1_BITMAP_BRUSH_PROPERTIES1 bbp = D2D1::BitmapBrushProperties1(
            D2D1_EXTEND_MODE_CLAMP, D2D1_EXTEND_MODE_CLAMP, D2D1_INTERPOLATION_MODE_LINEAR
        );
        winrt::com_ptr<ID2D1BitmapBrush1> br;
        if (SUCCEEDED(dc->CreateBitmapBrush(cover_bitmap, &bbp, nullptr, br.put())) && br) {
            D2D1_SIZE_F bsz = cover_bitmap->GetSize();
            float cw = rc.right - rc.left;
            float ch = rc.bottom - rc.top;
            float sc = std::max(cw / std::max(1.0f, bsz.width), ch / std::max(1.0f, bsz.height));
            D2D1::Matrix3x2F xf =
                D2D1::Matrix3x2F::Translation(-bsz.width * 0.5f, -bsz.height * 0.5f) *
                D2D1::Matrix3x2F::Scale(sc, sc) *
                D2D1::Matrix3x2F::Translation((rc.left + rc.right) * 0.5f, (rc.top + rc.bottom) * 0.5f);
            br->SetTransform(xf);
            br->SetOpacity(alpha);
            dc->FillRoundedRectangle(D2D1::RoundedRect(rc, radius, radius), br.get());
            drew = true;
        }
    }
    if (!drew) {
        winrt::com_ptr<ID2D1SolidColorBrush> fb_bg;
        if (SUCCEEDED(dc->CreateSolidColorBrush(D2D1::ColorF(0.15f, 0.15f, 0.17f, 0.88f * alpha), fb_bg.put())) && fb_bg) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(rc, radius, radius), fb_bg.get());
        }
        draw_lucide_icon(dc, LucideIcon::Music2, (rc.left + rc.right) * 0.5f, (rc.top + rc.bottom) * 0.5f, 14.0f, D2D1::ColorF(0.22f, 0.74f, 0.97f, 0.92f * alpha), 1.9f);
    }
    winrt::com_ptr<ID2D1SolidColorBrush> brd;
    if (SUCCEEDED(dc->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 0.14f * alpha), brd.put()))) {
        dc->DrawRoundedRectangle(D2D1::RoundedRect(rc, radius, radius), brd.get(), 1.0f);
    }
}

void draw_idle_visualizer_bars(
    ID2D1DeviceContext* dc,
    float right_x,
    float cy,
    const NotchMediaState& media,
    bool is_light,
    float alpha
) {
    constexpr int kBars = 4;
    float bar_w = 2.2f;
    float gap = 2.1f;
    float total_w = kBars * bar_w + (kBars - 1) * gap;
    float x = right_x - total_w;
    D2D1_COLOR_F col = media.is_playing
        ? D2D1::ColorF(0.96f, 0.28f, 0.52f, alpha)
        : (is_light ? D2D1::ColorF(0.25f, 0.28f, 0.35f, 0.45f * alpha) : D2D1::ColorF(1, 1, 1, 0.35f * alpha));
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(dc->CreateSolidColorBrush(col, br.put())) || !br) return;
    for (int i = 0; i < kBars; ++i) {
        float amp = media.is_playing
            ? std::clamp(media.spectrum[static_cast<size_t>(i * 4)], 0.20f, 1.0f)
            : 0.22f;
        float bh = 4.0f + amp * 11.0f;
        dc->FillRoundedRectangle(
            D2D1::RoundedRect(D2D1::RectF(x, cy - bh * 0.5f, x + bar_w, cy + bh * 0.5f), 1.1f, 1.1f),
            br.get()
        );
        x += bar_w + gap;
    }
}

} // namespace

void compute_idle_mode_dimensions(
    NotchIdleMode mode,
    const NotchConfig& cfg,
    const NotchIdleState& idle,
    const NotchMediaState& media,
    const NotchIdleNotifState& notif,
    const NotchWaterToastState& water_toast,
    const NotchPrayerToastState& prayer_toast,
    IDWriteFactory* dwrite,
    float& out_w,
    float& out_h,
    float& out_rb,
    float& out_re,
    const NotchQuickCaptureState* quick_capture
) {
    bool is_island = (cfg.shape == NotchShape::Island);
    float scale = (cfg.idle_size_preset == NotchSizePreset::Compact) ? 0.88f
        : (cfg.idle_size_preset == NotchSizePreset::Large ? 1.10f : 1.0f);

    switch (mode) {
        case NotchIdleMode::QuickTodo:
        case NotchIdleMode::QuickNote: {
            NotchQuickCaptureState fallback{};
            fallback.kind = (mode == NotchIdleMode::QuickTodo)
                ? NotchQuickCaptureKind::QuickTodo
                : NotchQuickCaptureKind::QuickNote;
            const NotchQuickCaptureState& qc = quick_capture ? *quick_capture : fallback;
            quick_capture_compute_dimensions(qc, is_island, cfg.ears_enabled, out_w, out_h, out_rb, out_re);
            return;
        }
        case NotchIdleMode::PrayerToast: {
            if (prayer_toast.is_prayer_time) {
                out_w = 548.0f;
                out_h = is_bottom_notch_position(cfg.position) ? 164.0f : 152.0f;
                out_rb = is_island ? 28.0f : 26.0f;
                out_re = (is_island || !cfg.ears_enabled) ? 0.0f : 18.0f;
            } else {
                out_w = 416.0f;
                out_h = 58.0f;
                out_rb = is_island ? 22.0f : 18.0f;
                out_re = (is_island || !cfg.ears_enabled) ? 0.0f : 14.0f;
            }
            return;
        }
        case NotchIdleMode::WaterToast: {
            if (water_toast.kind == NotchWaterToastKind::TimeToDrink) {
                out_w = 440.0f; out_h = 70.0f;
            } else if (water_toast.kind == NotchWaterToastKind::StreakThreatened) {
                out_w = 430.0f; out_h = 66.0f;
            } else {
                out_w = 380.0f; out_h = 58.0f;
            }
            out_rb = is_island ? 24.0f : 20.0f;
            out_re = (is_island || !cfg.ears_enabled) ? 0.0f : 16.0f;
            return;
        }
        case NotchIdleMode::NotifGreeting: {
            // 1:1 App.tsx:5265-5275: stage 1 compact = 76x52 (centered 50x50 Gili logo video), stage 2 expanded = content + 116px
            if (!notif.greeting_expanded) {
                out_w = 76.0f;
            } else {
                float tw = 220.0f;
                if (dwrite) {
                    std::string uname = notif.title;
                    if (uname.size() >= 5 && (uname.rfind("Hai, ", 0) == 0 || uname.rfind("hai, ", 0) == 0)) {
                        uname = uname.substr(5);
                    } else if (uname.size() >= 4 && (uname.rfind("Hi, ", 0) == 0 || uname.rfind("hi, ", 0) == 0)) {
                        uname = uname.substr(4);
                    }
                    std::string sal = notif.body;
                    for (char& c : sal) {
                        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
                    }
                    float w1 = measure_dwrite_text_width(dwrite, utf8_to_wide_idle(uname), L"Segoe UI", 13.5f, DWRITE_FONT_WEIGHT_BOLD);
                    float w2 = measure_dwrite_text_width(dwrite, utf8_to_wide_idle(sal), L"Segoe UI", 10.0f, DWRITE_FONT_WEIGHT_BOLD)
                        + static_cast<float>(sal.size()) * 0.85f;
                    tw = std::clamp(std::ceil(std::max(w1, w2) + 116.0f), 196.0f, 380.0f);
                }
                out_w = tw;
            }
            out_h = 52.0f;
            out_rb = is_island ? 26.0f : 18.0f;
            out_re = (is_island || !cfg.ears_enabled) ? 0.0f : 14.0f;
            return;
        }
        case NotchIdleMode::NotifHud: {
            out_w = 256.0f;
            out_h = 48.0f;
            out_rb = is_island ? 24.0f : 16.0f;
            out_re = (is_island || !cfg.ears_enabled) ? 0.0f : 14.0f;
            return;
        }
        case NotchIdleMode::NotifBanner: {
            NotchNotifBannerLayout L = compute_notch_notif_banner_layout(notif, dwrite);
            out_w = L.pill_w;
            out_h = L.pill_h;
            out_rb = is_island ? L.corner_rb_island : L.corner_rb_notch;
            out_re = (is_island || !cfg.ears_enabled) ? 0.0f : L.ear_re;
            return;
        }
        case NotchIdleMode::PomoCompleteAlert: {
            out_w = 520.0f;
            out_h = 112.0f;
            out_rb = 28.0f;
            out_re = (is_island || !cfg.ears_enabled) ? 0.0f : 18.0f;
            return;
        }
        case NotchIdleMode::Compact: {
            bool is_side = is_side_center_notch_position(cfg.position);
            out_w = is_side ? std::round(5.0f * scale) : std::round(54.0f * scale);
            out_h = is_side ? std::round(54.0f * scale) : std::round(5.0f * scale);
            out_rb = is_island ? (std::min(out_w, out_h) * 0.5f) : 3.0f;
            out_re = (is_island || !cfg.ears_enabled) ? 0.0f : 3.0f;
            return;
        }
        case NotchIdleMode::PomoIdle: {
            out_w = std::round(272.0f * scale);
            out_h = std::round(40.0f * scale);
            out_rb = is_island ? (out_h * 0.5f) : 16.0f;
            out_re = (is_island || !cfg.ears_enabled) ? 0.0f : 14.0f;
            return;
        }
        case NotchIdleMode::LyricsIdle: {
            bool compact = (cfg.idle_size_preset == NotchSizePreset::Compact);
            float art_sz = compact ? 26.0f : 30.0f;
            // Exact chrome width in draw_notch_lyrics_idle_pill: pad_x(11) + art_sz + gap(8) + viz_reserve(21) + pad_x(11) + 8px breathing room
            float base_pad = 11.0f + art_sz + 8.0f + 21.0f + 11.0f + 8.0f;

            float max_txt = 180.0f;
            if (media.lyrics_loading) {
                if (dwrite) {
                    max_txt = measure_dwrite_text_width(
                        dwrite,
                        trw(L"Mencari lirik tersinkron\x2026", L"Searching synced lyrics\x2026"),
                        L"Segoe UI", 11.0f, DWRITE_FONT_WEIGHT_MEDIUM
                    );
                }
            } else if (media.lyrics_instrumental) {
                if (dwrite) {
                    float cw = measure_dwrite_text_width(dwrite, utf8_to_wide_idle(tr("Instrumental", "Instrumental")), L"Segoe UI", 13.0f, DWRITE_FONT_WEIGHT_BOLD);
                    std::string sub = media.artist.empty() ? media.title : (media.title + " \xC2\xB7 " + media.artist);
                    float nw = sub.empty() ? 0.0f : measure_dwrite_text_width(dwrite, utf8_to_wide_idle(sub), L"Segoe UI", 9.5f, DWRITE_FONT_WEIGHT_MEDIUM);
                    max_txt = std::max(cw, nw);
                }
            } else {
                int active_idx = media.lyrics_synced
                    ? find_active_lyric_line_index(media.lyrics, media.position_sec + media.lyrics_offset_sec + 0.2)
                    : -1;
                float cw = 180.0f, nw = 0.0f;
                if (dwrite) {
                    if (active_idx >= 0 && active_idx < static_cast<int>(media.lyrics.size())) {
                        cw = measure_idle_lyric_line_width(dwrite, media.lyrics[static_cast<size_t>(active_idx)], 13.0f);
                        if (active_idx + 1 < static_cast<int>(media.lyrics.size())) {
                            nw = measure_idle_lyric_line_width(dwrite, media.lyrics[static_cast<size_t>(active_idx + 1)], 13.0f) * kIdleLyricNextScale;
                        }
                    } else {
                        std::string curr = media.title.empty() ? tr("Sedang Diputar", "Now Playing") : media.title;
                        cw = measure_dwrite_text_width(dwrite, utf8_to_wide_idle(curr), L"Segoe UI", 13.0f, DWRITE_FONT_WEIGHT_BOLD);
                        if (media.lyrics_synced && !media.lyrics.empty()) {
                            nw = measure_dwrite_text_width(dwrite, utf8_to_wide_idle(media.lyrics[0].text), L"Segoe UI", 9.5f, DWRITE_FONT_WEIGHT_MEDIUM);
                        }
                    }
                }
                max_txt = std::max(cw, nw);
            }

            out_w = std::clamp(std::ceil(max_txt + base_pad + (idle.ai_thinking ? 20.0f : 0.0f)), 172.0f, kIdleLyricMaxPillW);
            out_h = std::round((compact ? 40.0f : 46.0f) * (cfg.idle_size_preset == NotchSizePreset::Large ? 1.06f : 1.0f));
            out_rb = is_island ? (out_h * 0.5f) : 16.0f;
            out_re = (is_island || !cfg.ears_enabled) ? 0.0f : 14.0f;
            return;
        }
        case NotchIdleMode::MediaIdle: {
            float tw = 216.0f;
            if (dwrite) {
                float w1 = measure_dwrite_text_width(dwrite, utf8_to_wide_idle(media.title), L"Segoe UI", 13.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD);
                float w2 = measure_dwrite_text_width(dwrite, utf8_to_wide_idle(media.artist), L"Segoe UI", 10.5f, DWRITE_FONT_WEIGHT_MEDIUM);
                tw = std::clamp(std::ceil(std::max(w1, w2) + 88.0f), 170.0f, 296.0f);
            }
            out_w = std::round(tw * (cfg.idle_size_preset == NotchSizePreset::Compact ? 0.90f : (cfg.idle_size_preset == NotchSizePreset::Large ? 1.08f : 1.0f))) + (idle.ai_thinking ? 20.0f : 0.0f);
            out_h = std::round(46.0f * scale);
            out_rb = is_island ? (out_h * 0.5f) : 16.0f;
            out_re = (is_island || !cfg.ears_enabled) ? 0.0f : 14.0f;
            return;
        }
        case NotchIdleMode::StandardIdle:
        default:
            compute_notch_idle_dimensions_measured(dwrite, cfg, idle, out_w, out_h, out_rb, out_re);
            return;
    }
}

void draw_notch_media_idle_pill(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& body_rect,
    const NotchConfig& cfg,
    const NotchMediaState& media,
    const NotchMediaInteraction&,
    ID2D1Bitmap1* cover_bitmap,
    bool is_light,
    float alpha,
    bool ai_thinking,
    float ai_thinking_phase
) {
    if (!dc || !dwrite || alpha <= 0.02f) return;
    float cy = std::round((body_rect.top + body_rect.bottom) * 0.5f);
    bool compact = (cfg.idle_size_preset == NotchSizePreset::Compact);
    float art_sz = compact ? 26.0f : 32.0f;
    float pad_x = 12.0f;

    D2D1_RECT_F art_rc = D2D1::RectF(
        body_rect.left + pad_x,
        cy - art_sz * 0.5f,
        body_rect.left + pad_x + art_sz,
        cy + art_sz * 0.5f
    );
    draw_rounded_cover_art(dc, art_rc, compact ? 7.0f : 9.0f, cover_bitmap, alpha);

    float ai_reserve = ai_thinking ? 20.0f : 0.0f;
    float txt_l = art_rc.right + 9.0f;
    float txt_r = body_rect.right - pad_x - 21.0f - ai_reserve;
    if (txt_r > txt_l + 20.0f) {
        D2D1_COLOR_F fg = is_light ? D2D1::ColorF(0.11f, 0.11f, 0.12f, alpha) : D2D1::ColorF(1, 1, 1, 0.96f * alpha);
        D2D1_COLOR_F sub = is_light ? D2D1::ColorF(0.32f, 0.34f, 0.40f, alpha) : D2D1::ColorF(1, 1, 1, 0.56f * alpha);
        draw_notch_text(dc, dwrite, utf8_to_wide_idle(media.title), L"Segoe UI", 13.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(txt_l, cy - 15.0f, txt_r, cy + 1.0f), fg, DWRITE_TEXT_ALIGNMENT_LEADING);
        draw_notch_text(dc, dwrite, utf8_to_wide_idle(media.artist), L"Segoe UI", 10.5f, DWRITE_FONT_WEIGHT_MEDIUM,
            D2D1::RectF(txt_l, cy + 1.0f, txt_r, cy + 15.0f), sub, DWRITE_TEXT_ALIGNMENT_LEADING);
    }

    if (ai_thinking) {
        draw_idle_ai_thinking_spinner(dc, body_rect.right - pad_x - 29.0f, cy, ai_thinking_phase, is_light, alpha);
    }
    draw_idle_visualizer_bars(dc, body_rect.right - pad_x, cy, media, is_light, alpha);
}

void draw_notch_lyrics_idle_pill(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& body_rect,
    const NotchConfig& cfg,
    const NotchMediaState& media,
    const NotchMediaInteraction&,
    const NotchIdleOverlayInteraction& ov_inter,
    ID2D1Bitmap1* cover_bitmap,
    bool is_light,
    float alpha,
    bool ai_thinking,
    float ai_thinking_phase
) {
    if (!dc || !dwrite || alpha <= 0.02f) return;
    float cy = std::round((body_rect.top + body_rect.bottom) * 0.5f);
    bool compact = (cfg.idle_size_preset == NotchSizePreset::Compact);
    float art_sz = compact ? 26.0f : 30.0f;
    float pad_x = 11.0f;

    // 1) Left Album Cover
    D2D1_RECT_F art_rc = D2D1::RectF(
        body_rect.left + pad_x,
        cy - art_sz * 0.5f,
        body_rect.left + pad_x + art_sz,
        cy + art_sz * 0.5f
    );
    draw_rounded_cover_art(dc, art_rc, compact ? 7.0f : 8.0f, cover_bitmap, alpha);

    // 2) Right Live Audio Visualizer + optional background AI spinner
    if (ai_thinking) {
        draw_idle_ai_thinking_spinner(dc, body_rect.right - pad_x - 29.0f, cy, ai_thinking_phase, is_light, alpha);
    }
    draw_idle_visualizer_bars(dc, body_rect.right - pad_x, cy, media, is_light, alpha);

    // 3) Center 2-line Synced Lyrics (1:1 IdleLyrics.tsx + WordFillLyricsLine.tsx)
    float txt_l = art_rc.right + 8.0f;
    float txt_r = body_rect.right - pad_x - 21.0f - (ai_thinking ? 20.0f : 0.0f);
    if (txt_r <= txt_l + 20.0f) return;

    // 1:1 IdleLyrics.tsx:233-253 loading pulse state
    if (media.lyrics_loading) {
        float pulse = 0.55f + 0.45f * (0.5f + 0.5f * std::sin(ov_inter.lyric_loading_phase * 4.5f));
        D2D1_COLOR_F lcol = is_light
            ? D2D1::ColorF(0.18f, 0.22f, 0.30f, 0.60f * pulse * alpha)
            : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.52f * pulse * alpha);
        draw_notch_text(dc, dwrite, trw(L"Mencari lirik tersinkron…", L"Searching synced lyrics…"), L"Segoe UI", 11.0f, DWRITE_FONT_WEIGHT_MEDIUM,
            D2D1::RectF(txt_l, body_rect.top, txt_r, body_rect.bottom), lcol, DWRITE_TEXT_ALIGNMENT_CENTER);
        return;
    }

    double eff_t = media.position_sec + media.lyrics_offset_sec + 0.2;
    int active_idx = media.lyrics_synced ? find_active_lyric_line_index(media.lyrics, eff_t) : -1;

    auto lerp_col = [](const D2D1_COLOR_F& a, const D2D1_COLOR_F& b, float t) {
        float c = std::clamp(t, 0.0f, 1.0f);
        return D2D1::ColorF(a.r + (b.r - a.r) * c, a.g + (b.g - a.g) * c, a.b + (b.b - a.b) * c, a.a + (b.a - a.a) * c);
    };
    auto draw_glow_idle_word = [&](const std::wstring& txt, const D2D1_RECT_F& rc, const D2D1_COLOR_F& col, const D2D1_COLOR_F& halo_rgb, float glow_t, float layer_a, DWRITE_TEXT_ALIGNMENT align) {
        if (glow_t > 0.02f) {
            static constexpr float kOuter[4][2] = { { -1.4f, 0.0f }, { 1.4f, 0.0f }, { 0.0f, -1.2f }, { 0.0f, 1.2f } };
            static constexpr float kInner[4][2] = { { -0.6f, -0.6f }, { 0.6f, -0.6f }, { -0.6f, 0.6f }, { 0.6f, 0.6f } };
            D2D1_COLOR_F oc = D2D1::ColorF(halo_rgb.r, halo_rgb.g, halo_rgb.b, 0.14f * glow_t * layer_a);
            D2D1_COLOR_F ic = D2D1::ColorF(halo_rgb.r, halo_rgb.g, halo_rgb.b, 0.11f * glow_t * layer_a);
            for (const auto& o : kOuter) {
                draw_notch_text(dc, dwrite, txt, L"Segoe UI", 13.0f, DWRITE_FONT_WEIGHT_BOLD,
                    D2D1::RectF(rc.left + o[0], rc.top + o[1], rc.right + o[0], rc.bottom + o[1]), oc, align);
            }
            for (const auto& o : kInner) {
                draw_notch_text(dc, dwrite, txt, L"Segoe UI", 13.0f, DWRITE_FONT_WEIGHT_BOLD,
                    D2D1::RectF(rc.left + o[0], rc.top + o[1], rc.right + o[0], rc.bottom + o[1]), ic, align);
            }
        }
        draw_notch_text(dc, dwrite, txt, L"Segoe UI", 13.0f, DWRITE_FONT_WEIGHT_BOLD, rc, col, align);
    };

    auto draw_lyric_pair = [&](int idx, float y_shift, float layer_alpha, bool allow_marquee) {
        if (layer_alpha <= 0.01f) return;
        bool has_synced = (media.lyrics_synced && idx >= 0 && idx < static_cast<int>(media.lyrics.size()));
        std::string curr_txt = media.lyrics_instrumental
            ? tr("Instrumental", "Instrumental")
            : (has_synced ? media.lyrics[static_cast<size_t>(idx)].text : (media.title.empty() ? tr("Sedang Diputar", "Now Playing") : media.title));
        std::string next_txt;
        if (media.lyrics_instrumental) {
            next_txt = media.artist.empty() ? media.title : (media.title + " · " + media.artist);
        } else if (has_synced && idx + 1 < static_cast<int>(media.lyrics.size())) {
            next_txt = media.lyrics[static_cast<size_t>(idx + 1)].text;
        } else if (!has_synced && media.lyrics_synced && !media.lyrics.empty()) {
            next_txt = media.lyrics[0].text;
        }

        float line1_top = next_txt.empty() ? (cy - 10.0f + y_shift) : (cy - 16.0f + y_shift);
        float line1_bot = line1_top + 19.0f;
        float la = alpha * layer_alpha;

        D2D1_COLOR_F base_col = is_light
            ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.36f * la)
            : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.42f * la);
        D2D1_COLOR_F fill_col = is_light
            ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.98f * la)
            : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.98f * la);
        D2D1_COLOR_F halo_rgb = is_light
            ? D2D1::ColorF(0.04f, 0.45f, 0.95f, 1.0f)
            : D2D1::ColorF(1.0f, 1.0f, 1.0f, 1.0f);
        D2D1_COLOR_F next_col = is_light
            ? D2D1::ColorF(0.18f, 0.22f, 0.30f, 0.46f * la)
            : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.40f * la);

        float avail_w = txt_r - txt_l;
        auto compute_marquee_shift = [&](float total_w) -> float {
            if (!allow_marquee || total_w <= avail_w + 2.0f) return 0.0f;
            float overflow = total_w - avail_w;
            float travel_s = std::max(1.5f, overflow / 34.0f);
            float cycle_s = 1.1f + travel_s + 1.0f + travel_s;
            float ph = std::fmod(std::max(0.0f, ov_inter.lyric_marquee_sec), cycle_s);
            if (ph < 1.1f) return 0.0f;
            if (ph < 1.1f + travel_s) return overflow * ((ph - 1.1f) / travel_s);
            if (ph < 1.1f + travel_s + 1.0f) return overflow;
            return overflow * (1.0f - (ph - (1.1f + travel_s + 1.0f)) / travel_s);
        };

        if (has_synced && media.lyrics[static_cast<size_t>(idx)].is_real_word_timing &&
            !media.lyrics[static_cast<size_t>(idx)].words.empty()) {
            const auto& line = media.lyrics[static_cast<size_t>(idx)];
            double next_line_t = (idx + 1 < static_cast<int>(media.lyrics.size()))
                ? media.lyrics[static_cast<size_t>(idx + 1)].time_sec
                : (line.time_sec + 4.0);

            float space_w = 3.8f;
            std::vector<float> word_widths(line.words.size(), 0.0f);
            float total_w = 0.0f;
            for (size_t i = 0; i < line.words.size(); ++i) {
                word_widths[i] = measure_dwrite_text_width(dwrite, utf8_to_wide_idle(line.words[i].text), L"Segoe UI", 13.0f, DWRITE_FONT_WEIGHT_BOLD);
                total_w += word_widths[i] + (i + 1 < line.words.size() ? space_w : 0.0f);
            }

            float x = (total_w <= avail_w)
                ? (txt_l + (avail_w - total_w) * 0.5f)
                : (txt_l - compute_marquee_shift(total_w));
            for (size_t i = 0; i < line.words.size(); ++i) {
                const auto& w = line.words[i];
                double fb_end = (i + 1 < line.words.size()) ? line.words[i + 1].time_sec : next_line_t;
                NotchWordVisualAnim anim = compute_word_visual_anim(w, fb_end, eff_t);
                std::wstring wtxt = utf8_to_wide_idle(w.text);
                D2D1_RECT_F wrc = D2D1::RectF(x, line1_top, x + word_widths[i] + 2.0f, line1_bot);
                D2D1_COLOR_F col = lerp_col(base_col, fill_col, anim.color_t);
                draw_glow_idle_word(wtxt, wrc, col, halo_rgb, anim.glow_t, la, DWRITE_TEXT_ALIGNMENT_LEADING);
                x += word_widths[i] + space_w;
            }
        } else {
            std::wstring wtxt = utf8_to_wide_idle(curr_txt);
            float tw = measure_dwrite_text_width(dwrite, wtxt, L"Segoe UI", 13.0f, DWRITE_FONT_WEIGHT_BOLD);
            float pan = compute_marquee_shift(tw);
            D2D1_RECT_F lrc = (tw <= avail_w)
                ? D2D1::RectF(txt_l, line1_top, txt_r, line1_bot)
                : D2D1::RectF(txt_l - pan, line1_top, txt_l - pan + tw + 4.0f, line1_bot);
            DWRITE_TEXT_ALIGNMENT align = (tw <= avail_w) ? DWRITE_TEXT_ALIGNMENT_CENTER : DWRITE_TEXT_ALIGNMENT_LEADING;
            if (has_synced) {
                auto anim = compute_line_glow_anim(media.lyrics[static_cast<size_t>(idx)].time_sec, eff_t);
                draw_glow_idle_word(wtxt, lrc, lerp_col(base_col, fill_col, anim.color_t), halo_rgb, anim.glow_t, la, align);
            } else {
                draw_notch_text(dc, dwrite, wtxt, L"Segoe UI", 13.0f, DWRITE_FONT_WEIGHT_BOLD, lrc, fill_col, align);
            }
        }

        if (!next_txt.empty()) {
            draw_notch_text(dc, dwrite, utf8_to_wide_idle(next_txt), L"Segoe UI", 9.5f, DWRITE_FONT_WEIGHT_MEDIUM,
                D2D1::RectF(txt_l, line1_bot - 2.0f, txt_r, line1_bot + 12.0f), next_col, DWRITE_TEXT_ALIGNMENT_CENTER);
        }
    };

    dc->PushAxisAlignedClip(D2D1::RectF(txt_l, body_rect.top + 2.0f, txt_r, body_rect.bottom - 2.0f), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

    // Continuous GPU-transformed vertical scroll (100% jitter-free):
    // Every line renders at a fixed 13.0px DirectWrite font & constant vertical center (row_cy),
    // scaled purely via GPU Matrix3x2F::Scale(0.74 -> 1.00) so glyphs never re-hint or jump horizontally.
    if (!media.lyrics_instrumental && media.lyrics_synced && !media.lyrics.empty() && active_idx >= 0) {
        const int line_count = static_cast<int>(media.lyrics.size());
        float scroll_idx = ov_inter.idle_lyric_scroll_init
            ? (ov_inter.idle_lyric_scroll.position / kIdleLyricRowPitch)
            : static_cast<float>(active_idx);
        constexpr float kFixedFontSize = 13.0f;
        constexpr float kFixedRowH = 19.0f;
        float avail_w = txt_r - txt_l;
        float center_x = (txt_l + txt_r) * 0.5f;
        bool has_next_line = (active_idx + 1 < line_count);
        float base_cy = has_next_line ? (cy - 6.5f) : cy;

        auto compute_marquee_shift = [&](float total_w) -> float {
            if (total_w <= avail_w + 2.0f) return 0.0f;
            float overflow = total_w - avail_w;
            float travel_s = std::max(1.5f, overflow / 34.0f);
            float cycle_s = 1.1f + travel_s + 1.0f + travel_s;
            float ph = std::fmod(std::max(0.0f, ov_inter.lyric_marquee_sec), cycle_s);
            if (ph < 1.1f) return 0.0f;
            if (ph < 1.1f + travel_s) return overflow * ((ph - 1.1f) / travel_s);
            if (ph < 1.1f + travel_s + 1.0f) return overflow;
            return overflow * (1.0f - (ph - (1.1f + travel_s + 1.0f)) / travel_s);
        };

        int lo = std::max(0, static_cast<int>(std::floor(scroll_idx)) - 1);
        int hi = std::min(line_count - 1, static_cast<int>(std::ceil(scroll_idx)) + 2);
        D2D1_COLOR_F halo_rgb = is_light
            ? D2D1::ColorF(0.04f, 0.45f, 0.95f, 1.0f)
            : D2D1::ColorF(1.0f, 1.0f, 1.0f, 1.0f);

        D2D1_MATRIX_3X2_F saved_xf{};
        dc->GetTransform(&saved_xf);

        for (int i = lo; i <= hi; ++i) {
            float rel = static_cast<float>(i) - scroll_idx;
            float vis_a = 1.0f;
            if (rel < 0.0f) {
                vis_a = std::clamp(1.0f + rel * 1.45f, 0.0f, 1.0f);
            } else if (rel > 1.0f) {
                vis_a = std::clamp(1.0f - (rel - 1.0f) * 1.45f, 0.0f, 1.0f);
            }
            if (vis_a <= 0.01f) continue;

            float focus_t = std::clamp(1.0f - std::abs(rel), 0.0f, 1.0f);
            float sc = 0.74f + 0.26f * focus_t;
            float dy = rel * kIdleLyricRowPitch;
            float row_top = base_cy - kFixedRowH * 0.5f;
            float row_bot = base_cy + kFixedRowH * 0.5f;
            float la = alpha * vis_a;

            const auto& line = media.lyrics[static_cast<size_t>(i)];
            const std::string& ltxt = line.text.empty() ? std::string("\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2") : line.text;

            dc->SetTransform(
                D2D1::Matrix3x2F::Scale(sc, sc, D2D1::Point2F(center_x, base_cy)) *
                D2D1::Matrix3x2F::Translation(0.0f, dy) *
                saved_xf
            );

            if (line.is_real_word_timing && !line.words.empty()) {
                double next_line_t = (i + 1 < line_count)
                    ? media.lyrics[static_cast<size_t>(i + 1)].time_sec
                    : (line.time_sec + 4.0);
                float dim_a = is_light ? (0.46f + 0.52f * focus_t) : (0.40f + 0.58f * focus_t);
                D2D1_COLOR_F dim_col = is_light
                    ? D2D1::ColorF(0.06f + 0.12f * (1.0f - focus_t), 0.09f + 0.13f * (1.0f - focus_t), 0.16f + 0.14f * (1.0f - focus_t), dim_a * la)
                    : D2D1::ColorF(1.0f, 1.0f, 1.0f, dim_a * la);
                D2D1_COLOR_F base_col = is_light
                    ? D2D1::ColorF(0.06f, 0.09f, 0.16f, (0.36f + 0.06f * focus_t) * la)
                    : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.42f * la);
                D2D1_COLOR_F fill_col = is_light
                    ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.98f * la)
                    : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.98f * la);

                constexpr float kSpaceW = kIdleLyricWordSpaceW;
                std::vector<float> word_widths(line.words.size(), 0.0f);
                float total_w = 0.0f;
                for (size_t wi = 0; wi < line.words.size(); ++wi) {
                    word_widths[wi] = measure_dwrite_text_width(dwrite, utf8_to_wide_idle(line.words[wi].text), L"Segoe UI", kFixedFontSize, DWRITE_FONT_WEIGHT_BOLD);
                    total_w += word_widths[wi] + (wi + 1 < line.words.size() ? kSpaceW : 0.0f);
                }

                const float max_pill_text_avail = kIdleLyricMaxPillW - (11.0f + art_sz + 8.0f + 21.0f + 11.0f + (ai_thinking ? 20.0f : 0.0f));
                float scaled_avail = avail_w / std::max(0.5f, sc);
                float unscaled_left = center_x - scaled_avail * 0.5f;
                // Only switch to left-aligned marquee when the line truly exceeds max pill width,
                // never mid-resize while the pill is expanding to fit it (avoids center <-> left snap).
                bool is_overflow = (total_w > max_pill_text_avail + 1.0f);
                float pan = (i == active_idx && is_overflow && focus_t > 0.85f) ? compute_marquee_shift(total_w + 4.0f) : 0.0f;
                float x = !(i == active_idx && is_overflow)
                    ? (center_x - total_w * 0.5f)
                    : (unscaled_left + 2.0f - pan);
                for (size_t wi = 0; wi < line.words.size(); ++wi) {
                    const auto& w = line.words[wi];
                    std::wstring wtxt = utf8_to_wide_idle(w.text);
                    D2D1_RECT_F wrc = D2D1::RectF(x, row_top, x + word_widths[wi] + 2.0f, row_bot);
                    if (i == active_idx) {
                        double fb_end = (wi + 1 < line.words.size()) ? line.words[wi + 1].time_sec : next_line_t;
                        NotchWordVisualAnim anim = compute_word_visual_anim(w, fb_end, eff_t);
                        D2D1_COLOR_F active_col = lerp_col(base_col, fill_col, anim.color_t);
                        D2D1_COLOR_F col = lerp_col(dim_col, active_col, focus_t);
                        if (anim.glow_t * focus_t > 0.03f) {
                            static constexpr float kGlowOff[2][2] = { { -1.0f, -0.8f }, { 1.0f, 0.8f } };
                            D2D1_COLOR_F gc = D2D1::ColorF(halo_rgb.r, halo_rgb.g, halo_rgb.b, 0.22f * anim.glow_t * focus_t * la);
                            for (const auto& o : kGlowOff) {
                                D2D1_RECT_F gr = D2D1::RectF(wrc.left + o[0], wrc.top + o[1], wrc.right + o[0], wrc.bottom + o[1]);
                                draw_notch_text(dc, dwrite, wtxt, L"Segoe UI", kFixedFontSize, DWRITE_FONT_WEIGHT_BOLD, gr, gc, DWRITE_TEXT_ALIGNMENT_LEADING, true);
                            }
                        }
                        draw_notch_text(dc, dwrite, wtxt, L"Segoe UI", kFixedFontSize, DWRITE_FONT_WEIGHT_BOLD, wrc, col, DWRITE_TEXT_ALIGNMENT_LEADING, true);
                    } else {
                        draw_notch_text(dc, dwrite, wtxt, L"Segoe UI", kFixedFontSize, DWRITE_FONT_WEIGHT_BOLD, wrc, dim_col, DWRITE_TEXT_ALIGNMENT_LEADING, true);
                    }
                    x += word_widths[wi] + kSpaceW;
                }
            } else {
                float dim_a = is_light ? (0.46f + 0.52f * focus_t) : (0.40f + 0.58f * focus_t);
                D2D1_COLOR_F col = is_light
                    ? D2D1::ColorF(0.06f + 0.12f * (1.0f - focus_t), 0.09f + 0.13f * (1.0f - focus_t), 0.16f + 0.14f * (1.0f - focus_t), dim_a * la)
                    : D2D1::ColorF(1.0f, 1.0f, 1.0f, dim_a * la);
                std::wstring wtxt = utf8_to_wide_idle(ltxt);
                float tw = measure_dwrite_text_width(dwrite, wtxt, L"Segoe UI", kFixedFontSize, DWRITE_FONT_WEIGHT_BOLD);
                const float max_pill_text_avail = kIdleLyricMaxPillW - (11.0f + art_sz + 8.0f + 21.0f + 11.0f + (ai_thinking ? 20.0f : 0.0f));
                float scaled_avail = avail_w / std::max(0.5f, sc);
                float unscaled_left = center_x - scaled_avail * 0.5f;
                float unscaled_right = center_x + scaled_avail * 0.5f;
                bool is_overflow = (tw > max_pill_text_avail + 1.0f);
                bool left_align = (i == active_idx && is_overflow);
                float pan = (left_align && focus_t > 0.85f) ? compute_marquee_shift(tw + 4.0f) : 0.0f;
                D2D1_RECT_F lrc = left_align
                    ? D2D1::RectF(unscaled_left + 2.0f - pan, row_top, unscaled_left + 2.0f - pan + tw + 4.0f, row_bot)
                    : D2D1::RectF(unscaled_left, row_top, unscaled_right, row_bot);
                DWRITE_TEXT_ALIGNMENT align = left_align ? DWRITE_TEXT_ALIGNMENT_LEADING : DWRITE_TEXT_ALIGNMENT_CENTER;
                if (i == active_idx && focus_t > 0.5f) {
                    auto anim = compute_line_glow_anim(line.time_sec, eff_t);
                    if (anim.glow_t * focus_t > 0.03f) {
                        static constexpr float kGlowOff[2][2] = { { -1.0f, -0.8f }, { 1.0f, 0.8f } };
                        D2D1_COLOR_F gc = D2D1::ColorF(halo_rgb.r, halo_rgb.g, halo_rgb.b, 0.22f * anim.glow_t * focus_t * la);
                        for (const auto& o : kGlowOff) {
                            D2D1_RECT_F gr = D2D1::RectF(lrc.left + o[0], lrc.top + o[1], lrc.right + o[0], lrc.bottom + o[1]);
                            draw_notch_text(dc, dwrite, wtxt, L"Segoe UI", kFixedFontSize, DWRITE_FONT_WEIGHT_BOLD, gr, gc, align, true);
                        }
                    }
                }
                draw_notch_text(dc, dwrite, wtxt, L"Segoe UI", kFixedFontSize, DWRITE_FONT_WEIGHT_BOLD, lrc, col, align, true);
            }
        }
        dc->SetTransform(saved_xf);
    } else {
        draw_lyric_pair(active_idx, 0.0f, 1.0f, true);
    }

    dc->PopAxisAlignedClip();
}

void draw_notch_pomo_idle_pill(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& body_rect,
    const NotchConfig&,
    const NotchPomoState& pomo,
    const std::string& focused_task,
    bool is_light,
    float alpha
) {
    if (!dc || !dwrite || alpha <= 0.02f) return;
    float cy = (body_rect.top + body_rect.bottom) * 0.5f;
    bool is_focus = (pomo.mode == NotchPomoMode::Focus);

    D2D1_COLOR_F ring_col = !pomo.is_running
        ? (is_light ? D2D1::ColorF(0.58f, 0.64f, 0.72f, alpha) : D2D1::ColorF(0.48f, 0.48f, 0.53f, alpha))
        : (is_focus
            ? (is_light ? D2D1::ColorF(0.88f, 0.11f, 0.28f, alpha) : D2D1::ColorF(1.0f, 0.54f, 0.48f, alpha))
            : (is_light ? D2D1::ColorF(0.05f, 0.58f, 0.53f, alpha) : D2D1::ColorF(0.37f, 0.92f, 0.83f, alpha)));
    D2D1_COLOR_F track_col = is_light ? D2D1::ColorF(0.89f, 0.91f, 0.94f, alpha) : D2D1::ColorF(0.16f, 0.16f, 0.19f, alpha);

    // Left 20x20 circular progress ring
    float rcx = body_rect.left + 26.0f;
    float rad = 8.2f;
    winrt::com_ptr<ID2D1SolidColorBrush> trk_br, act_br;
    dc->CreateSolidColorBrush(track_col, trk_br.put());
    dc->CreateSolidColorBrush(ring_col, act_br.put());
    if (trk_br) dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(rcx, cy), rad, rad), trk_br.get(), 2.6f);

    float prog = (pomo.total_sec > 0) ? std::clamp(static_cast<float>(pomo.remaining_sec) / static_cast<float>(pomo.total_sec), 0.0f, 1.0f) : 0.0f;
    if (act_br && prog > 0.01f) {
        if (prog >= 0.995f) {
            dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(rcx, cy), rad, rad), act_br.get(), 2.6f);
        } else {
            winrt::com_ptr<ID2D1Factory> factory;
            dc->GetFactory(factory.put());
            winrt::com_ptr<ID2D1PathGeometry> geo;
            winrt::com_ptr<ID2D1GeometrySink> sink;
            if (factory && SUCCEEDED(factory->CreatePathGeometry(geo.put())) && SUCCEEDED(geo->Open(sink.put()))) {
                float sweep = prog * 2.0f * kPiIdle;
                float a0 = -kPiIdle * 0.5f;
                float a1 = a0 + sweep;
                sink->BeginFigure(D2D1::Point2F(rcx + rad * std::cos(a0), cy + rad * std::sin(a0)), D2D1_FIGURE_BEGIN_HOLLOW);
                D2D1_ARC_SEGMENT seg{};
                seg.point = D2D1::Point2F(rcx + rad * std::cos(a1), cy + rad * std::sin(a1));
                seg.size = D2D1::SizeF(rad, rad);
                seg.sweepDirection = D2D1_SWEEP_DIRECTION_CLOCKWISE;
                seg.arcSize = (sweep > kPiIdle) ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL;
                sink->AddArc(seg);
                sink->EndFigure(D2D1_FIGURE_END_OPEN);
                sink->Close();
                winrt::com_ptr<ID2D1StrokeStyle> ss;
                factory->CreateStrokeStyle(D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND), nullptr, 0, ss.put());
                dc->DrawGeometry(geo.get(), act_br.get(), 2.6f, ss.get());
            }
        }
    }
    if (!pomo.is_running && act_br) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(rcx - 2.6f, cy - 3.2f, rcx - 0.8f, cy + 3.2f), 0.8f, 0.8f), act_br.get());
        dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(rcx + 0.8f, cy - 3.2f, rcx + 2.6f, cy + 3.2f), 0.8f, 0.8f), act_br.get());
    }

    // Task title (center-left)
    std::string label = focused_task.empty() ? (is_focus ? tr("Sesi Fokus", "Focus Session") : tr("Waktu Istirahat", "Break Time")) : focused_task;
    D2D1_COLOR_F lbl_col = is_light ? D2D1::ColorF(0.22f, 0.25f, 0.30f, alpha) : D2D1::ColorF(1, 1, 1, 0.85f * alpha);
    draw_notch_text(dc, dwrite, utf8_to_wide_idle(label), L"Segoe UI", 12.0f, DWRITE_FONT_WEIGHT_MEDIUM,
        D2D1::RectF(rcx + 16.0f, body_rect.top, body_rect.right - 72.0f, body_rect.bottom), lbl_col, DWRITE_TEXT_ALIGNMENT_LEADING);

    // Right tabular MM:SS countdown
    D2D1_COLOR_F tm_col = is_focus
        ? (is_light ? D2D1::ColorF(0.11f, 0.11f, 0.12f, alpha) : D2D1::ColorF(1, 1, 1, alpha))
        : (is_light ? D2D1::ColorF(0.05f, 0.58f, 0.53f, alpha) : D2D1::ColorF(0.37f, 0.92f, 0.83f, alpha));
    draw_notch_text(dc, dwrite, utf8_to_wide_idle(pomo_format_mmss(pomo.remaining_sec)), L"Segoe UI", 14.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
        D2D1::RectF(body_rect.right - 70.0f, body_rect.top, body_rect.right - 18.0f, body_rect.bottom), tm_col, DWRITE_TEXT_ALIGNMENT_TRAILING);
}

void draw_notch_pomo_complete_alert(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& body_rect,
    const NotchPomoAlertState& alert,
    const NotchIdleOverlayInteraction& inter,
    bool is_light,
    float alpha
) {
    if (!dc || !dwrite || alpha <= 0.02f) return;
    float cy = (body_rect.top + body_rect.bottom) * 0.5f;
    bool focus_done = alert.finished_focus;

    D2D1_COLOR_F accent = focus_done
        ? (is_light ? D2D1::ColorF(0.88f, 0.11f, 0.28f, alpha) : D2D1::ColorF(1.0f, 0.54f, 0.48f, alpha))
        : (is_light ? D2D1::ColorF(0.05f, 0.58f, 0.53f, alpha) : D2D1::ColorF(0.37f, 0.92f, 0.83f, alpha));
    D2D1_COLOR_F tint = accent;
    tint.a = 0.16f * alpha;
    D2D1_COLOR_F fg = is_light ? D2D1::ColorF(0.11f, 0.11f, 0.12f, alpha) : D2D1::ColorF(1, 1, 1, alpha);
    D2D1_COLOR_F sub = is_light ? D2D1::ColorF(0.45f, 0.47f, 0.52f, alpha) : D2D1::ColorF(0.63f, 0.63f, 0.67f, alpha);

    // Left 50x50 completion ring with check icon
    float rcx = body_rect.left + 45.0f;
    winrt::com_ptr<ID2D1SolidColorBrush> ring_br, fill_br;
    dc->CreateSolidColorBrush(accent, ring_br.put());
    dc->CreateSolidColorBrush(tint, fill_br.put());
    if (fill_br) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(rcx, cy), 19.0f, 19.0f), fill_br.get());
    if (ring_br) dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(rcx, cy), 22.0f, 22.0f), ring_br.get(), 3.0f);
    draw_lucide_icon(dc, LucideIcon::Check, rcx, cy, 20.0f, accent, 2.6f);

    // Right action buttons: [Skip] [Start Break / Start Focus]
    D2D1_RECT_F accept_rc = D2D1::RectF(body_rect.right - 122.0f, cy - 18.0f, body_rect.right - 18.0f, cy + 18.0f);
    D2D1_RECT_F skip_rc = D2D1::RectF(accept_rc.left - 66.0f, cy - 18.0f, accept_rc.left - 8.0f, cy + 18.0f);

    winrt::com_ptr<ID2D1SolidColorBrush> skip_bg, skip_brd, acc_bg;
    dc->CreateSolidColorBrush(inter.hovered == NotchIdleOverlayHitZone::PomoAlertSkipBtn
        ? (is_light ? D2D1::ColorF(0, 0, 0, 0.10f * alpha) : D2D1::ColorF(1, 1, 1, 0.10f * alpha))
        : (is_light ? D2D1::ColorF(0, 0, 0, 0.05f * alpha) : D2D1::ColorF(1, 1, 1, 0.04f * alpha)), skip_bg.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.15f * alpha) : D2D1::ColorF(0.23f, 0.23f, 0.27f, alpha), skip_brd.put());
    dc->CreateSolidColorBrush(accent, acc_bg.put());

    if (skip_bg) dc->FillRoundedRectangle(D2D1::RoundedRect(skip_rc, 11.0f, 11.0f), skip_bg.get());
    if (skip_brd) dc->DrawRoundedRectangle(D2D1::RoundedRect(skip_rc, 11.0f, 11.0f), skip_brd.get(), 1.0f);
    draw_notch_text(dc, dwrite, trw(L"Lewati", L"Skip"), L"Segoe UI", 12.0f, DWRITE_FONT_WEIGHT_MEDIUM, skip_rc, fg);

    if (acc_bg) dc->FillRoundedRectangle(D2D1::RoundedRect(accept_rc, 11.0f, 11.0f), acc_bg.get());
    D2D1_COLOR_F acc_txt = is_light ? D2D1::ColorF(1, 1, 1, alpha) : D2D1::ColorF(0.06f, 0.06f, 0.08f, alpha);
    draw_notch_text(dc, dwrite, focus_done ? trw(L"Mulai Istirahat", L"Start Break") : trw(L"Mulai Fokus", L"Start Focus"), L"Segoe UI", 12.0f, DWRITE_FONT_WEIGHT_BOLD, accept_rc, acc_txt);

    // Center text stack
    float tl = rcx + 34.0f;
    float tr_x = skip_rc.left - 12.0f;
    draw_notch_text(dc, dwrite, focus_done ? trw(L"FOKUS SELESAI", L"FOCUS COMPLETE") : trw(L"ISTIRAHAT SELESAI", L"BREAK COMPLETE"), L"Segoe UI", 10.0f, DWRITE_FONT_WEIGHT_BOLD,
        D2D1::RectF(tl, cy - 30.0f, tr_x, cy - 16.0f), accent, DWRITE_TEXT_ALIGNMENT_LEADING);

    char title_buf[64]{};
    std::snprintf(title_buf, sizeof(title_buf), focus_done ? tr("Waktunya istirahat %dm", "Time for a %dm break") : tr("Siap fokus %dm", "Ready for %dm focus"), alert.next_duration_min);
    draw_notch_text(dc, dwrite, utf8_to_wide_idle(title_buf), L"Segoe UI", 16.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
        D2D1::RectF(tl, cy - 15.0f, tr_x, cy + 9.0f), fg, DWRITE_TEXT_ALIGNMENT_LEADING);

    char sub_buf[128]{};
    if (!alert.task_title.empty()) {
        std::string t_short = alert.task_title.size() > 22 ? (alert.task_title.substr(0, 21) + "…") : alert.task_title;
        std::snprintf(sub_buf, sizeof(sub_buf), tr("%s · %d/%d · %dm hari ini", "%s · %d/%d · %dm today"),
            t_short.c_str(), alert.cycle_session, alert.sessions_per_cycle, alert.today_focus_min);
    } else {
        std::snprintf(sub_buf, sizeof(sub_buf), tr("Sesi %d/%d · %d mnt hari ini", "Session %d/%d · %d min today"),
            alert.cycle_session, alert.sessions_per_cycle, alert.today_focus_min);
    }
    draw_notch_text(dc, dwrite, utf8_to_wide_idle(sub_buf), L"Segoe UI", 11.0f, DWRITE_FONT_WEIGHT_NORMAL,
        D2D1::RectF(tl, cy + 10.0f, tr_x, cy + 28.0f), sub, DWRITE_TEXT_ALIGNMENT_LEADING);
}

} // namespace gili
