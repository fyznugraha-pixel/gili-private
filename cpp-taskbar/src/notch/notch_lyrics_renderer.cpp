#include "notch/notch_lyrics_renderer.h"
#include "notch/notch_idle_glyphs.h"
#include "notch/notch_lucide_icons.h"

#include <winrt/base.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace gili {

namespace {

constexpr float kLineGap = 10.0f;
constexpr float kInactiveLineH = 18.5f;
constexpr float kActiveSingleLineH = 21.0f;
constexpr float kActiveWrapRowH = 18.5f;
constexpr float kDefaultLyricsViewW = 322.0f;
constexpr float kToolbarH = 22.0f;
constexpr float kDropRowH = 18.5f;

std::wstring utf8_to_wide_lyrics(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return {};
    std::wstring out(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), out.data(), n);
    return out;
}

bool pt_in_rc(const D2D1_RECT_F& r, float x, float y) {
    return x >= r.left && x <= r.right && y >= r.top && y <= r.bottom;
}

struct LyricsToolbarRects {
    D2D1_RECT_F off_rc{};
    D2D1_RECT_F off_minus{};
    D2D1_RECT_F off_reset{};
    D2D1_RECT_F off_plus{};
    D2D1_RECT_F prov_rc{};
    D2D1_RECT_F ref_rc{};
    D2D1_RECT_F share_rc{};
    D2D1_RECT_F view_rc{};
    D2D1_RECT_F drop_rc{};
};

LyricsToolbarRects compute_lyrics_rects(const D2D1_RECT_F& rect) {
    LyricsToolbarRects r{};
    float bar_y = rect.top;
    r.off_rc = D2D1::RectF(rect.left, bar_y, rect.left + 66.0f, bar_y + kToolbarH);
    r.off_minus = D2D1::RectF(r.off_rc.left, bar_y, r.off_rc.left + 19.0f, bar_y + kToolbarH);
    r.off_reset = D2D1::RectF(r.off_rc.left + 19.0f, bar_y, r.off_rc.right - 19.0f, bar_y + kToolbarH);
    r.off_plus = D2D1::RectF(r.off_rc.right - 19.0f, bar_y, r.off_rc.right, bar_y + kToolbarH);

    float share_x = rect.right - 22.0f;
    float ref_x = share_x - 27.0f;
    float prov_w = std::min(120.0f, std::max(74.0f, ref_x - r.off_rc.right - 10.0f));
    r.prov_rc = D2D1::RectF(ref_x - prov_w - 5.0f, bar_y, ref_x - 5.0f, bar_y + kToolbarH);
    r.ref_rc = D2D1::RectF(ref_x, bar_y, ref_x + 22.0f, bar_y + kToolbarH);
    r.share_rc = D2D1::RectF(share_x, bar_y, share_x + 22.0f, bar_y + kToolbarH);
    r.view_rc = D2D1::RectF(rect.left, rect.top + 28.0f, rect.right, rect.bottom);

    float drop_w = 148.0f;
    float drop_h = 8.0f + 7.0f * kDropRowH;
    float drop_r = std::min(rect.right, r.prov_rc.right + 24.0f);
    float drop_l = std::max(rect.left, drop_r - drop_w);
    float drop_t = r.prov_rc.bottom + 4.0f;
    float drop_b = std::min(rect.bottom + 2.0f, drop_t + drop_h);
    r.drop_rc = D2D1::RectF(drop_l, drop_t, drop_r, drop_b);
    return r;
}

std::vector<std::pair<int, D2D1_RECT_F>> compute_fallback_chip_rects(const D2D1_RECT_F& view_rc, const NotchMediaState& media) {
    std::vector<std::pair<int, D2D1_RECT_F>> chips;
    const auto& providers = notch_lyrics_providers_meta();
    float start_y = view_rc.top + 56.0f;
    float chip_h = 20.0f;
    float gap_x = 5.0f;
    float gap_y = 5.0f;

    float row_w = view_rc.right - view_rc.left;
    float x = view_rc.left + 6.0f;
    float y = start_y;
    for (int i = 0; i < static_cast<int>(providers.size()); ++i) {
        if (media.selected_lyrics_provider == providers[static_cast<size_t>(i)].id) continue;
        float w = std::max(46.0f, static_cast<float>(std::char_traits<char>::length(providers[static_cast<size_t>(i)].badge)) * 5.8f + 16.0f);
        if (x > view_rc.left + 6.0f && (x - view_rc.left) + w > row_w - 6.0f) {
            x = view_rc.left + 6.0f;
            y += chip_h + gap_y;
        }
        if (y + chip_h > view_rc.bottom) break;
        chips.emplace_back(i, D2D1::RectF(x, y, x + w, y + chip_h));
        x += w + gap_x;
    }
    return chips;
}

D2D1_COLOR_F lerp_color(const D2D1_COLOR_F& a, const D2D1_COLOR_F& b, float t) {
    float c = std::clamp(t, 0.0f, 1.0f);
    return D2D1::ColorF(
        a.r + (b.r - a.r) * c,
        a.g + (b.g - a.g) * c,
        a.b + (b.b - a.b) * c,
        a.a + (b.a - a.a) * c
    );
}

float ease_out_cubic_f(float t) {
    float c = std::clamp(t, 0.0f, 1.0f);
    float inv = 1.0f - c;
    return 1.0f - inv * inv * inv;
}

// Multi-ring soft halo mimicking CSS `text-shadow: 0 0 12px rgba(255,255,255,0.58), 0 0 4px rgba(255,255,255,0.32)`
void draw_luminous_word_text(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const std::wstring& txt,
    const wchar_t* font,
    float font_size,
    DWRITE_FONT_WEIGHT weight,
    const D2D1_RECT_F& rc,
    const D2D1_COLOR_F& text_col,
    const D2D1_COLOR_F& halo_rgb,
    float glow_t,
    float alpha,
    bool no_snap = false
) {
    if (glow_t > 0.02f) {
        // Outer soft bloom (~12px halo feel) + tighter inner glow (~4px feel)
        static constexpr float kOuterOff[4][2] = { { -1.6f, 0.0f }, { 1.6f, 0.0f }, { 0.0f, -1.4f }, { 0.0f, 1.4f } };
        static constexpr float kInnerOff[4][2] = { { -0.7f, -0.7f }, { 0.7f, -0.7f }, { -0.7f, 0.7f }, { 0.7f, 0.7f } };
        D2D1_COLOR_F outer_c = D2D1::ColorF(halo_rgb.r, halo_rgb.g, halo_rgb.b, 0.145f * glow_t * alpha);
        D2D1_COLOR_F inner_c = D2D1::ColorF(halo_rgb.r, halo_rgb.g, halo_rgb.b, 0.115f * glow_t * alpha);
        for (const auto& o : kOuterOff) {
            D2D1_RECT_F gr = D2D1::RectF(rc.left + o[0], rc.top + o[1], rc.right + o[0], rc.bottom + o[1]);
            draw_notch_text(dc, dwrite, txt, font, font_size, weight, gr, outer_c, DWRITE_TEXT_ALIGNMENT_LEADING, no_snap);
        }
        for (const auto& o : kInnerOff) {
            D2D1_RECT_F gr = D2D1::RectF(rc.left + o[0], rc.top + o[1], rc.right + o[0], rc.bottom + o[1]);
            draw_notch_text(dc, dwrite, txt, font, font_size, weight, gr, inner_c, DWRITE_TEXT_ALIGNMENT_LEADING, no_snap);
        }
    }
    draw_notch_text(dc, dwrite, txt, font, font_size, weight, rc, text_col, DWRITE_TEXT_ALIGNMENT_LEADING, no_snap);
}

// 1:1 WordFillLyricsLine.tsx: 180ms ease-out color + 240ms ease-out luminous halo (zero mid-word sweep, zero vertical hop)
void draw_word_glow_active_line(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const NotchLyricLine& line,
    double next_line_time,
    double cur_time,
    const D2D1_RECT_F& line_rc,
    float active_scale_t,
    bool is_light,
    float alpha
) {
    const wchar_t* font = L"Segoe UI";
    // Fixed 14.5px DirectWrite layout scaled via GPU Matrix3x2F (0.862 -> 1.0) so glyphs never re-hint or re-wrap mid-transition.
    constexpr float kFixedActiveFont = 14.5f;
    const float sc = 0.862f + 0.138f * std::clamp(active_scale_t, 0.0f, 1.0f);
    const bool apply_scale = (sc < 0.998f);
    DWRITE_FONT_WEIGHT weight = DWRITE_FONT_WEIGHT_BOLD;

    D2D1_COLOR_F base_col = is_light
        ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.34f * alpha)
        : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.36f * alpha);
    D2D1_COLOR_F fill_col = is_light
        ? D2D1::ColorF(0.04f, 0.06f, 0.12f, alpha)
        : D2D1::ColorF(1.0f, 1.0f, 1.0f, alpha);
    D2D1_COLOR_F halo_rgb = is_light
        ? D2D1::ColorF(0.04f, 0.45f, 0.95f, 1.0f)
        : D2D1::ColorF(1.0f, 1.0f, 1.0f, 1.0f);

    D2D1_MATRIX_3X2_F saved_xf{};
    if (apply_scale) {
        dc->GetTransform(&saved_xf);
        D2D1_POINT_2F pivot = D2D1::Point2F(line_rc.left, (line_rc.top + line_rc.bottom) * 0.5f);
        dc->SetTransform(D2D1::Matrix3x2F::Scale(sc, sc, pivot) * saved_xf);
    }

    // Honest line-timed fallback (LRCLIB / QQ Music LRC): whole line eases color 180ms + glow 240ms
    if (!line.is_real_word_timing || line.words.empty()) {
        auto anim = compute_line_glow_anim(line.time_sec, cur_time);
        D2D1_COLOR_F col = lerp_color(base_col, fill_col, anim.color_t);
        std::wstring full = utf8_to_wide_lyrics(line.text);
        D2D1_RECT_F scaled_rc = line_rc;
        if (apply_scale) {
            scaled_rc.right = line_rc.left + (line_rc.right - line_rc.left) / sc;
        }
        draw_luminous_word_text(dc, dwrite, full, font, kFixedActiveFont, weight, scaled_rc, col, halo_rgb, anim.glow_t * active_scale_t, alpha, apply_scale);
        if (apply_scale) dc->SetTransform(saved_xf);
        return;
    }

    float cur_x = line_rc.left;
    float row_h = 18.5f;
    float space_w = 4.0f;
    float max_x = line_rc.right;

    struct PlacedWord {
        std::wstring text;
        float x = 0.0f;
        int row = 0;
        float w = 0.0f;
        NotchWordVisualAnim anim{};
    };
    std::vector<PlacedWord> placed;
    placed.reserve(line.words.size());
    int row_idx = 0;

    for (size_t i = 0; i < line.words.size(); ++i) {
        const auto& w = line.words[i];
        double fallback_end = (i + 1 < line.words.size()) ? line.words[i + 1].time_sec : next_line_time;
        NotchWordVisualAnim anim = compute_word_visual_anim(w, fallback_end, cur_time);

        std::wstring word_w = utf8_to_wide_lyrics(w.text);
        float word_w_dip = measure_dwrite_text_width(dwrite, word_w, font, kFixedActiveFont, weight);

        if (cur_x > line_rc.left && cur_x + word_w_dip > max_x) {
            cur_x = line_rc.left;
            ++row_idx;
            if (row_idx >= 4) break;
        }

        placed.push_back(PlacedWord{ std::move(word_w), cur_x, row_idx, word_w_dip, anim });
        cur_x += word_w_dip + space_w;
    }

    int total_rows = row_idx + 1;
    float total_h = static_cast<float>(total_rows) * row_h;
    float start_y = (line_rc.top + line_rc.bottom - total_h) * 0.5f;

    for (const auto& pw : placed) {
        float wy = start_y + static_cast<float>(pw.row) * row_h;
        D2D1_RECT_F w_rc = D2D1::RectF(
            pw.x,
            wy,
            std::min(max_x, pw.x + pw.w + 2.0f),
            wy + row_h
        );
        D2D1_COLOR_F col = lerp_color(base_col, fill_col, pw.anim.color_t);
        draw_luminous_word_text(dc, dwrite, pw.text, font, kFixedActiveFont, weight, w_rc, col, halo_rgb, pw.anim.glow_t * active_scale_t, alpha, apply_scale);
    }
    if (apply_scale) dc->SetTransform(saved_xf);
}

void draw_provider_dropdown(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& drop_rc,
    const NotchMediaState& media,
    const NotchMediaInteraction& inter,
    bool is_light,
    float alpha
) {
    winrt::com_ptr<ID2D1SolidColorBrush> bg_br, brd_br, hov_br, dot_br;
    dc->CreateSolidColorBrush(
        is_light ? D2D1::ColorF(0.97f, 0.98f, 0.99f, 0.98f * alpha)
                 : D2D1::ColorF(0.09f, 0.09f, 0.11f, 0.98f * alpha),
        bg_br.put()
    );
    dc->CreateSolidColorBrush(
        is_light ? D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.15f * alpha)
                 : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.16f * alpha),
        brd_br.put()
    );
    dc->CreateSolidColorBrush(
        is_light ? D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.07f * alpha)
                 : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.09f * alpha),
        hov_br.put()
    );
    dc->CreateSolidColorBrush(D2D1::ColorF(0.20f, 0.83f, 0.60f, alpha), dot_br.put());

    if (bg_br) dc->FillRoundedRectangle(D2D1::RoundedRect(drop_rc, 11.0f, 11.0f), bg_br.get());
    if (brd_br) dc->DrawRoundedRectangle(D2D1::RoundedRect(drop_rc, 11.0f, 11.0f), brd_br.get(), 1.0f);

    const auto& providers = notch_lyrics_providers_meta();
    D2D1_COLOR_F fg = is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, alpha) : D2D1::ColorF(1, 1, 1, 0.96f * alpha);
    D2D1_COLOR_F dim = is_light ? D2D1::ColorF(0.22f, 0.25f, 0.32f, 0.80f * alpha) : D2D1::ColorF(1, 1, 1, 0.72f * alpha);
    D2D1_COLOR_F blue = D2D1::ColorF(0.38f, 0.65f, 0.98f, alpha);

    dc->PushAxisAlignedClip(D2D1::RectF(drop_rc.left + 2.0f, drop_rc.top + 3.0f, drop_rc.right - 2.0f, drop_rc.bottom - 3.0f), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    float y = drop_rc.top + 4.0f;
    for (int i = 0; i < static_cast<int>(providers.size()); ++i) {
        const auto& p = providers[static_cast<size_t>(i)];
        D2D1_RECT_F row_rc = D2D1::RectF(drop_rc.left + 4.0f, y, drop_rc.right - 4.0f, y + kDropRowH);
        bool is_sel = (media.selected_lyrics_provider == p.id);
        bool is_delivered = (!media.active_lyrics_provider_id.empty() && media.active_lyrics_provider_id == p.id);
        bool is_hov = (inter.hovered == NotchMediaHitZone::LyricsProviderItem && inter.hovered_provider_idx == i);

        if (is_hov && hov_br) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(row_rc, 6.0f, 6.0f), hov_br.get());
        }
        float row_cy = (row_rc.top + row_rc.bottom) * 0.5f;
        if (is_delivered && dot_br) {
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(row_rc.left + 8.0f, row_cy), 2.8f, 2.8f), dot_br.get());
        }
        draw_notch_text(
            dc, dwrite, utf8_to_wide_lyrics(p.name), L"Segoe UI", 10.0f,
            is_sel ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_MEDIUM,
            D2D1::RectF(row_rc.left + 16.0f, row_rc.top, row_rc.right - 20.0f, row_rc.bottom),
            (is_sel || is_hov) ? fg : dim, DWRITE_TEXT_ALIGNMENT_LEADING
        );
        if (is_sel) {
            draw_lucide_icon(dc, LucideIcon::Check, row_rc.right - 10.0f, row_cy, 11.0f, blue, 2.2f);
        }
        y += kDropRowH;
    }
    dc->PopAxisAlignedClip();
}

struct LyricRowLayout {
    float top = 0.0f;
    float height = kInactiveLineH;
    float center() const { return top + height * 0.5f; }
};

int estimate_active_wrapped_rows(
    const NotchLyricLine& line,
    float view_w,
    IDWriteFactory* dwrite
) {
    if (!line.is_real_word_timing || line.words.empty()) return 1;
    float max_w = std::max(120.0f, view_w);
    float cur_x = 0.0f;
    int rows = 1;
    for (const auto& w : line.words) {
        float ww = dwrite
            ? measure_dwrite_text_width(dwrite, utf8_to_wide_lyrics(w.text), L"Segoe UI", 14.5f, DWRITE_FONT_WEIGHT_BOLD)
            : static_cast<float>(w.text.size()) * 7.6f;
        if (cur_x > 0.0f && cur_x + ww > max_w) {
            cur_x = 0.0f;
            ++rows;
            if (rows >= 4) return 4;
        }
        cur_x += ww + 4.0f;
    }
    return rows;
}

std::vector<LyricRowLayout> compute_lyric_row_layouts(
    const NotchMediaState& media,
    int active_idx,
    float view_w,
    IDWriteFactory* dwrite
) {
    std::vector<LyricRowLayout> out;
    out.reserve(media.lyrics.size());
    float y = 0.0f;
    for (int i = 0; i < static_cast<int>(media.lyrics.size()); ++i) {
        float h = kInactiveLineH;
        if (i == active_idx) {
            int rows = estimate_active_wrapped_rows(media.lyrics[static_cast<size_t>(i)], view_w, dwrite);
            h = (rows >= 2) ? (static_cast<float>(rows) * kActiveWrapRowH + 2.0f) : kActiveSingleLineH;
        }
        out.push_back(LyricRowLayout{ y, h });
        y += h + kLineGap;
    }
    return out;
}

} // namespace

bool step_notch_lyrics_scroll(
    const NotchMediaState& media,
    NotchMediaInteraction& inter,
    float dt_sec,
    IDWriteFactory* dwrite,
    float view_w
) {
    if (!media.lyrics_synced || media.lyrics.empty()) return false;
    double eff_t = media.position_sec + media.lyrics_offset_sec + 0.2;
    int active_idx = find_active_lyric_line_index(media.lyrics, eff_t);
    auto layouts = compute_lyric_row_layouts(media, active_idx, view_w > 40.0f ? view_w : kDefaultLyricsViewW, dwrite);
    float target_y = (active_idx >= 0 && active_idx < static_cast<int>(layouts.size()))
        ? layouts[static_cast<size_t>(active_idx)].center()
        : 0.0f;
    bool moving = false;

    if (!inter.scroll_initialized) {
        inter.lyrics_scroll_y.snap(target_y);
        inter.scroll_initialized = true;
        inter.prev_active_lyric_idx = active_idx;
        inter.curr_active_lyric_idx = active_idx;
        inter.lyric_line_trans_t = 1.0f;
        return false;
    }

    if (active_idx != inter.curr_active_lyric_idx) {
        inter.prev_active_lyric_idx = inter.curr_active_lyric_idx;
        inter.curr_active_lyric_idx = active_idx;
        inter.lyric_line_trans_t = 0.0f;
        moving = true;
    }
    if (inter.lyric_line_trans_t < 1.0f) {
        // 1:1 LyricsView.tsx transition-all duration-300
        inter.lyric_line_trans_t = std::min(1.0f, inter.lyric_line_trans_t + dt_sec / 0.30f);
        moving = true;
    }

    if (GetTickCount64() >= inter.user_scroll_until_ms) {
        inter.lyrics_scroll_y.target = target_y;
    }
    // Critically damped smooth scroll (matches CSS scroll-behavior: smooth, zero overshoot bounce)
    if (inter.lyrics_scroll_y.step(dt_sec, SpringParams{ 180.0f, 27.0f, 1.0f })) {
        moving = true;
    }
    return moving;
}

void draw_notch_lyrics_view(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& rect,
    const NotchMediaState& media,
    const NotchMediaInteraction& inter,
    bool is_light,
    float alpha
) {
    if (!dc || !dwrite || alpha <= 0.02f) return;

    LyricsToolbarRects r = compute_lyrics_rects(rect);
    winrt::com_ptr<ID2D1SolidColorBrush> pill_bg, pill_hov, pill_brd;
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.06f * alpha) : D2D1::ColorF(1, 1, 1, 0.06f * alpha), pill_bg.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.12f * alpha) : D2D1::ColorF(1, 1, 1, 0.13f * alpha), pill_hov.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.12f * alpha) : D2D1::ColorF(1, 1, 1, 0.11f * alpha), pill_brd.put());

    D2D1_COLOR_F pill_fg = is_light
        ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.80f * alpha)
        : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.78f * alpha);
    D2D1_COLOR_F fg_bright = is_light
        ? D2D1::ColorF(0.04f, 0.06f, 0.12f, alpha)
        : D2D1::ColorF(1.0f, 1.0f, 1.0f, alpha);

    // 1) Left: Offset Calibrator Pill [- 0.0s +] (shown when synced)
    if (media.lyrics_synced && !media.lyrics.empty()) {
        if (pill_bg) dc->FillRoundedRectangle(D2D1::RoundedRect(r.off_rc, 11.0f, 11.0f), pill_bg.get());
        if (pill_brd) dc->DrawRoundedRectangle(D2D1::RoundedRect(r.off_rc, 11.0f, 11.0f), pill_brd.get(), 1.0f);

        char off_buf[16]{};
        if (std::abs(media.lyrics_offset_sec) < 0.05) {
            std::snprintf(off_buf, sizeof(off_buf), "0.0s");
        } else {
            std::snprintf(off_buf, sizeof(off_buf), "%+.1fs", media.lyrics_offset_sec);
        }
        draw_notch_text(dc, dwrite, L"-", L"Consolas", 10.5f, DWRITE_FONT_WEIGHT_BOLD, r.off_minus,
            inter.hovered == NotchMediaHitZone::LyricsOffsetMinus ? fg_bright : pill_fg);
        draw_notch_text(dc, dwrite, utf8_to_wide_lyrics(off_buf), L"Consolas", 9.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, r.off_reset,
            inter.hovered == NotchMediaHitZone::LyricsOffsetReset ? D2D1::ColorF(0.38f, 0.65f, 0.98f, alpha) : pill_fg);
        draw_notch_text(dc, dwrite, L"+", L"Consolas", 10.5f, DWRITE_FONT_WEIGHT_BOLD, r.off_plus,
            inter.hovered == NotchMediaHitZone::LyricsOffsetPlus ? fg_bright : pill_fg);
    }

    // 2) Right: [Provider Badge ⌄] + [↻] + [Share]
    bool prov_hi = (media.provider_dropdown_open || inter.hovered == NotchMediaHitZone::LyricsProviderBtn);
    bool ref_hi = (inter.hovered == NotchMediaHitZone::LyricsRefreshBtn);
    bool share_hi = (inter.hovered == NotchMediaHitZone::LyricsShareBtn);
    if (pill_bg && pill_hov && pill_brd) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(r.prov_rc, 11.0f, 11.0f), prov_hi ? pill_hov.get() : pill_bg.get());
        dc->DrawRoundedRectangle(D2D1::RoundedRect(r.prov_rc, 11.0f, 11.0f), pill_brd.get(), 1.0f);

        dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(r.ref_rc.left + 11.0f, r.ref_rc.top + 11.0f), 11.0f, 11.0f),
            ref_hi ? pill_hov.get() : pill_bg.get());
        dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(r.ref_rc.left + 11.0f, r.ref_rc.top + 11.0f), 11.0f, 11.0f), pill_brd.get(), 1.0f);

        dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(r.share_rc.left + 11.0f, r.share_rc.top + 11.0f), 11.0f, 11.0f),
            share_hi ? pill_hov.get() : pill_bg.get());
        dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(r.share_rc.left + 11.0f, r.share_rc.top + 11.0f), 11.0f, 11.0f), pill_brd.get(), 1.0f);
    }

    std::wstring badge_w = utf8_to_wide_lyrics(format_lyrics_provider_badge(media));
    draw_notch_text(dc, dwrite, badge_w, L"Segoe UI", 9.5f, DWRITE_FONT_WEIGHT_MEDIUM,
        D2D1::RectF(r.prov_rc.left + 8.0f, r.prov_rc.top, r.prov_rc.right - 16.0f, r.prov_rc.bottom),
        prov_hi ? fg_bright : pill_fg, DWRITE_TEXT_ALIGNMENT_LEADING);
    draw_lucide_icon(dc, LucideIcon::ChevronDown, r.prov_rc.right - 10.0f, r.prov_rc.top + 11.0f, 10.0f, pill_fg, 2.2f);
    draw_lucide_icon(dc, LucideIcon::RotateCw, r.ref_rc.left + 11.0f, r.ref_rc.top + 11.0f, 11.0f,
        media.lyrics_loading ? D2D1::ColorF(0.38f, 0.65f, 0.98f, alpha) : (ref_hi ? fg_bright : pill_fg), 2.1f);
    draw_lucide_icon(dc, LucideIcon::Share2, r.share_rc.left + 11.0f, r.share_rc.top + 11.0f, 11.0f, share_hi ? fg_bright : pill_fg, 2.1f);

    // 3) Main Lyrics Body
    if (media.lyrics_loading) {
        draw_notch_text(dc, dwrite, L"Searching synced lyrics…", L"Segoe UI", 12.0f, DWRITE_FONT_WEIGHT_MEDIUM,
            r.view_rc, pill_fg, DWRITE_TEXT_ALIGNMENT_CENTER);
    } else if (media.lyrics_instrumental) {
        draw_notch_text(dc, dwrite, L"Instrumental Track", L"Segoe UI", 12.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(r.view_rc.left, r.view_rc.top + 36.0f, r.view_rc.right, r.view_rc.top + 56.0f), fg_bright, DWRITE_TEXT_ALIGNMENT_CENTER);
        draw_notch_text(dc, dwrite, L"Enjoy the music", L"Segoe UI", 11.0f, DWRITE_FONT_WEIGHT_NORMAL,
            D2D1::RectF(r.view_rc.left, r.view_rc.top + 56.0f, r.view_rc.right, r.view_rc.top + 74.0f), pill_fg, DWRITE_TEXT_ALIGNMENT_CENTER);
    } else if (media.lyrics.empty()) {
        if (!media.has_media) {
            draw_notch_text(dc, dwrite, L"Play audio to see synced lyrics", L"Segoe UI", 12.0f, DWRITE_FONT_WEIGHT_MEDIUM,
                r.view_rc, pill_fg, DWRITE_TEXT_ALIGNMENT_CENTER);
        } else {
            draw_notch_text(dc, dwrite, L"Lyrics not found", L"Segoe UI", 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                D2D1::RectF(r.view_rc.left, r.view_rc.top + 14.0f, r.view_rc.right, r.view_rc.top + 34.0f), fg_bright, DWRITE_TEXT_ALIGNMENT_CENTER);
            draw_notch_text(dc, dwrite, L"Try another library:", L"Segoe UI", 9.5f, DWRITE_FONT_WEIGHT_MEDIUM,
                D2D1::RectF(r.view_rc.left, r.view_rc.top + 36.0f, r.view_rc.right, r.view_rc.top + 52.0f), pill_fg, DWRITE_TEXT_ALIGNMENT_CENTER);
            const auto& providers = notch_lyrics_providers_meta();
            auto chips = compute_fallback_chip_rects(r.view_rc, media);
            for (const auto& [pidx, crc] : chips) {
                bool chov = (inter.hovered == NotchMediaHitZone::LyricsFallbackChip && inter.hovered_provider_idx == pidx);
                if (pill_bg && pill_hov) dc->FillRoundedRectangle(D2D1::RoundedRect(crc, 10.0f, 10.0f), chov ? pill_hov.get() : pill_bg.get());
                if (pill_brd) dc->DrawRoundedRectangle(D2D1::RoundedRect(crc, 10.0f, 10.0f), pill_brd.get(), 1.0f);
                draw_notch_text(dc, dwrite, utf8_to_wide_lyrics(providers[static_cast<size_t>(pidx)].badge),
                    L"Segoe UI", 9.5f, DWRITE_FONT_WEIGHT_MEDIUM, crc, chov ? fg_bright : pill_fg);
            }
        }
    } else if (!media.lyrics_synced) {
        // Plain unsynced lyrics (e.g. Genius)
        dc->PushAxisAlignedClip(r.view_rc, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        D2D1_COLOR_F plain_col = is_light
            ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.72f * alpha)
            : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.72f * alpha);
        float y = r.view_rc.top + 4.0f - inter.plain_lyrics_scroll_y;
        for (size_t i = 0; i < media.lyrics.size() && y < r.view_rc.bottom; ++i) {
            if (y + 22.0f >= r.view_rc.top) {
                D2D1_RECT_F lrc = D2D1::RectF(r.view_rc.left, y, r.view_rc.right, y + 22.0f);
                draw_notch_text(dc, dwrite, utf8_to_wide_lyrics(media.lyrics[i].text), L"Segoe UI", 12.0f,
                    DWRITE_FONT_WEIGHT_MEDIUM, lrc, plain_col, DWRITE_TEXT_ALIGNMENT_LEADING);
            }
            y += 22.0f;
        }
        dc->PopAxisAlignedClip();
    } else {
        double eff_t = media.position_sec + media.lyrics_offset_sec + 0.2;
        int active_idx = find_active_lyric_line_index(media.lyrics, eff_t);
        float center_y = r.view_rc.top + (r.view_rc.bottom - r.view_rc.top) * 0.42f;
        float view_w = std::max(120.0f, r.view_rc.right - r.view_rc.left);
        auto layouts = compute_lyric_row_layouts(media, active_idx, view_w, dwrite);
        float scroll_y = inter.lyrics_scroll_y.position;

        dc->PushAxisAlignedClip(r.view_rc, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        float line_ease = ease_out_cubic_f(inter.lyric_line_trans_t);
        for (int i = 0; i < static_cast<int>(media.lyrics.size()); ++i) {
            const auto& lay = layouts[static_cast<size_t>(i)];
            float y = center_y + (lay.top - scroll_y);
            if (y + lay.height < r.view_rc.top - 6.0f || y > r.view_rc.bottom + 6.0f) continue;

            float dist = std::abs((y + lay.height * 0.5f) - center_y);
            float edge_fade = std::clamp(1.0f - (dist / std::max(40.0f, (r.view_rc.bottom - r.view_rc.top) * 0.58f)), 0.14f, 1.0f);
            D2D1_RECT_F line_rc = D2D1::RectF(r.view_rc.left, y, r.view_rc.right, y + lay.height);

            if (i == active_idx) {
                double next_t = (i + 1 < static_cast<int>(media.lyrics.size()))
                    ? media.lyrics[static_cast<size_t>(i + 1)].time_sec
                    : (media.duration_sec > 0.0 ? media.duration_sec : media.lyrics[static_cast<size_t>(i)].time_sec + 4.0);
                float act_t = (i == inter.curr_active_lyric_idx) ? line_ease : 1.0f;
                draw_word_glow_active_line(
                    dc, dwrite, media.lyrics[static_cast<size_t>(i)], next_t,
                    eff_t, line_rc, act_t, is_light, alpha
                );
            } else {
                bool hov = (inter.hovered == NotchMediaHitZone::LyricLine && inter.hovered_lyric_idx == i);
                float leaving_t = (i == inter.prev_active_lyric_idx && inter.prev_active_lyric_idx != active_idx && inter.lyric_line_trans_t < 1.0f)
                    ? (1.0f - line_ease)
                    : 0.0f;
                float base_dim = hov ? 0.72f : 0.30f;
                float dim = base_dim + (1.0f - base_dim) * leaving_t;
                D2D1_COLOR_F col = is_light
                    ? D2D1::ColorF(0.06f, 0.09f, 0.16f, dim * edge_fade * alpha)
                    : D2D1::ColorF(1.0f, 1.0f, 1.0f, dim * edge_fade * alpha);
                std::wstring txt = utf8_to_wide_lyrics(media.lyrics[static_cast<size_t>(i)].text);
                if (leaving_t > 0.01f) {
                    // Scale smoothly via GPU transform from fixed 14.5px layout (zero DirectWrite re-hinting jitter)
                    float sc = 0.862f + 0.138f * leaving_t;
                    D2D1_MATRIX_3X2_F saved_xf{};
                    dc->GetTransform(&saved_xf);
                    D2D1_POINT_2F pivot = D2D1::Point2F(line_rc.left, (line_rc.top + line_rc.bottom) * 0.5f);
                    dc->SetTransform(D2D1::Matrix3x2F::Scale(sc, sc, pivot) * saved_xf);
                    D2D1_RECT_F scaled_rc = line_rc;
                    scaled_rc.right = line_rc.left + (line_rc.right - line_rc.left) / sc;
                    draw_notch_text(
                        dc, dwrite, txt, L"Segoe UI", 14.5f,
                        DWRITE_FONT_WEIGHT_BOLD,
                        scaled_rc, col, DWRITE_TEXT_ALIGNMENT_LEADING, true
                    );
                    dc->SetTransform(saved_xf);
                } else {
                    draw_notch_text(
                        dc, dwrite, txt, L"Segoe UI", 12.5f,
                        DWRITE_FONT_WEIGHT_MEDIUM,
                        line_rc, col, DWRITE_TEXT_ALIGNMENT_LEADING
                    );
                }
            }
        }
        dc->PopAxisAlignedClip();
    }

    // 4) Provider Dropdown Overlay (rendered on top of lyrics viewport)
    if (media.provider_dropdown_open) {
        draw_provider_dropdown(dc, dwrite, r.drop_rc, media, inter, is_light, alpha);
    }
}

NotchMediaHitResult hit_test_notch_lyrics_view(
    const D2D1_RECT_F& rect,
    const NotchMediaState& media,
    const NotchMediaInteraction& inter,
    float x_dip,
    float y_dip,
    IDWriteFactory* dwrite
) {
    NotchMediaHitResult res{};
    LyricsToolbarRects r = compute_lyrics_rects(rect);

    if (media.provider_dropdown_open) {
        if (pt_in_rc(r.prov_rc, x_dip, y_dip)) {
            res.zone = NotchMediaHitZone::LyricsProviderBtn;
            return res;
        }
        if (pt_in_rc(r.drop_rc, x_dip, y_dip)) {
            int idx = static_cast<int>((y_dip - (r.drop_rc.top + 4.0f)) / kDropRowH);
            if (idx >= 0 && idx < 7) {
                res.zone = NotchMediaHitZone::LyricsProviderItem;
                res.provider_item_index = idx;
                return res;
            }
        }
        res.zone = NotchMediaHitZone::LyricsProviderBackdrop;
        return res;
    }

    if (media.lyrics_synced && !media.lyrics.empty()) {
        if (pt_in_rc(r.off_minus, x_dip, y_dip)) { res.zone = NotchMediaHitZone::LyricsOffsetMinus; return res; }
        if (pt_in_rc(r.off_reset, x_dip, y_dip)) { res.zone = NotchMediaHitZone::LyricsOffsetReset; return res; }
        if (pt_in_rc(r.off_plus, x_dip, y_dip)) { res.zone = NotchMediaHitZone::LyricsOffsetPlus; return res; }
    }
    if (pt_in_rc(r.prov_rc, x_dip, y_dip)) { res.zone = NotchMediaHitZone::LyricsProviderBtn; return res; }
    if (pt_in_rc(r.ref_rc, x_dip, y_dip)) { res.zone = NotchMediaHitZone::LyricsRefreshBtn; return res; }
    if (pt_in_rc(r.share_rc, x_dip, y_dip)) { res.zone = NotchMediaHitZone::LyricsShareBtn; return res; }

    if (!media.lyrics_loading && !media.lyrics_instrumental && media.lyrics.empty() && media.has_media) {
        auto chips = compute_fallback_chip_rects(r.view_rc, media);
        for (const auto& [pidx, crc] : chips) {
            if (pt_in_rc(crc, x_dip, y_dip)) {
                res.zone = NotchMediaHitZone::LyricsFallbackChip;
                res.provider_item_index = pidx;
                return res;
            }
        }
    }

    if (media.lyrics_synced && !media.lyrics.empty() && pt_in_rc(r.view_rc, x_dip, y_dip)) {
        double eff_t = media.position_sec + media.lyrics_offset_sec + 0.2;
        int active_idx = find_active_lyric_line_index(media.lyrics, eff_t);
        float center_y = r.view_rc.top + (r.view_rc.bottom - r.view_rc.top) * 0.42f;
        float view_w = std::max(120.0f, r.view_rc.right - r.view_rc.left);
        auto layouts = compute_lyric_row_layouts(media, active_idx, view_w, dwrite);
        float scroll_y = inter.lyrics_scroll_y.position;
        for (int i = 0; i < static_cast<int>(media.lyrics.size()); ++i) {
            const auto& lay = layouts[static_cast<size_t>(i)];
            float y = center_y + (lay.top - scroll_y);
            if (y_dip >= y - kLineGap * 0.5f && y_dip <= y + lay.height + kLineGap * 0.5f) {
                res.zone = NotchMediaHitZone::LyricLine;
                res.lyric_line_index = i;
                return res;
            }
        }
    }
    return res;
}

} // namespace gili
