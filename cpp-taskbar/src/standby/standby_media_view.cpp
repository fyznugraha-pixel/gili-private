#include "standby/standby_media_view.h"

#include <winrt/base.h>

#include <algorithm>
#include <cmath>

namespace gili {

namespace {

D2D1_COLOR_F lerp_sb_col(D2D1_COLOR_F a, D2D1_COLOR_F b, float t) {
    float k = std::clamp(t, 0.0f, 1.0f);
    return D2D1::ColorF(
        a.r + (b.r - a.r) * k,
        a.g + (b.g - a.g) * k,
        a.b + (b.b - a.b) * k,
        a.a + (b.a - a.a) * k
    );
}

struct CachedWordSlot {
    std::wstring text;
    winrt::com_ptr<IDWriteTextLayout> layout;
    float x = 0.0f;
    float y_off = 0.0f;
    float width = 0.0f;
};

struct CachedLyricRow {
    std::wstring wide_text;
    winrt::com_ptr<IDWriteTextLayout> text_layout;
    std::vector<CachedWordSlot> word_slots;
    bool use_word_slots = false;
    float height = 42.0f;
    float center_y = 21.0f;
};

struct CachedStandbyLyricsLayout {
    IDWriteFactory* dwrite = nullptr;
    size_t line_count = 0;
    int avail_w_q = 0;
    int fs_q = 0;
    uint64_t content_sig = 0;
    float lyr_fs = 28.0f;
    float line_h = 36.0f;
    std::vector<CachedLyricRow> rows;
};

CachedStandbyLyricsLayout& sb_lyrics_layout_cache() {
    static CachedStandbyLyricsLayout c;
    return c;
}

uint64_t hash_lyrics_content(const NotchMediaState& media) {
    uint64_t h = 14695981039346656037ull;
    auto mix = [&](uint64_t v) {
        h ^= v;
        h *= 1099511628211ull;
    };
    mix(static_cast<uint64_t>(media.lyrics.size()));
    mix(media.lyrics_synced ? 1ull : 0ull);
    for (const auto& ln : media.lyrics) {
        mix(static_cast<uint64_t>(ln.text.size()));
        for (unsigned char c : ln.text) mix(c);
        mix(ln.is_real_word_timing ? 131ull : 17ull);
        mix(static_cast<uint64_t>(ln.words.size()));
    }
    return h;
}

struct MediaStageLayout {
    float stage_l = 0.0f;
    float stage_r = 0.0f;
    float left_l = 0.0f;
    float left_w = 0.0f;
    float right_l = 0.0f;
    float right_r = 0.0f;
    float lyr_top = 0.0f;
    float lyr_bot = 0.0f;
    float lyr_avail_w = 0.0f;
    float lyr_fs = 28.0f;
    float row_gap = 22.0f;
};

MediaStageLayout compute_media_stage_layout(float width_dip, float height_dip) {
    MediaStageLayout lo{};
    float pad_x = std::clamp(width_dip * 0.068f, 48.0f, 112.0f);
    lo.stage_l = pad_x;
    lo.stage_r = std::max(lo.stage_l + 420.0f, width_dip - pad_x);
    float inner_w = lo.stage_r - lo.stage_l;
    float col_gap = std::clamp(inner_w * 0.056f, 44.0f, 84.0f);
    lo.left_l = lo.stage_l;
    lo.left_w = std::clamp(inner_w * 0.39f, 270.0f, 560.0f);
    lo.right_l = lo.left_l + lo.left_w + col_gap;
    lo.right_r = lo.stage_r;
    lo.lyr_top = std::max(84.0f, height_dip * 0.115f);
    lo.lyr_bot = height_dip - std::max(72.0f, height_dip * 0.095f);
    if (lo.lyr_bot < lo.lyr_top + 200.0f) {
        lo.lyr_top = height_dip * 0.12f;
        lo.lyr_bot = height_dip * 0.88f;
    }
    // Leave small right headroom for the 1.032x active-line scale transform
    lo.lyr_avail_w = std::max(180.0f, (lo.right_r - lo.right_l - 12.0f) / 1.035f);
    lo.lyr_fs = std::clamp(std::min(lo.lyr_avail_w * 0.044f, height_dip * 0.041f), 22.0f, 39.0f);
    lo.row_gap = std::clamp(lo.lyr_fs * 0.64f, 18.0f, 26.0f);
    return lo;
}

const CachedStandbyLyricsLayout& ensure_lyrics_layout(
    IDWriteFactory* dwrite,
    float width_dip,
    float height_dip,
    const NotchMediaState& media
) {
    auto& c = sb_lyrics_layout_cache();
    MediaStageLayout lo = compute_media_stage_layout(width_dip, height_dip);
    float avail_w = lo.lyr_avail_w;
    float lyr_fs = lo.lyr_fs;
    int avail_q = static_cast<int>(std::round(avail_w));
    int fs_q = static_cast<int>(std::round(lyr_fs * 2.0f));
    uint64_t sig = hash_lyrics_content(media);

    if (c.dwrite == dwrite && c.line_count == media.lyrics.size() &&
        c.avail_w_q == avail_q && c.fs_q == fs_q && c.content_sig == sig) {
        return c;
    }

    c = CachedStandbyLyricsLayout{};
    c.dwrite = dwrite;
    c.line_count = media.lyrics.size();
    c.avail_w_q = avail_q;
    c.fs_q = fs_q;
    c.content_sig = sig;
    c.lyr_fs = lyr_fs;
    c.line_h = lyr_fs * 1.32f;
    if (!dwrite || media.lyrics.empty()) return c;

    winrt::com_ptr<IDWriteTextFormat> fmt_wrap;
    if (SUCCEEDED(dwrite->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STYLE_NORMAL,
            DWRITE_FONT_STRETCH_NORMAL, lyr_fs, L"en-US", fmt_wrap.put())) && fmt_wrap) {
        fmt_wrap->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        fmt_wrap->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
        fmt_wrap->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP);
    }
    winrt::com_ptr<IDWriteTextFormat> fmt_nowrap;
    if (SUCCEEDED(dwrite->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STYLE_NORMAL,
            DWRITE_FONT_STRETCH_NORMAL, lyr_fs, L"en-US", fmt_nowrap.put())) && fmt_nowrap) {
        fmt_nowrap->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        fmt_nowrap->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        fmt_nowrap->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    }

    const float row_gap = lo.row_gap;
    const float space_w = lyr_fs * 0.28f;
    float acc_y = 0.0f;
    c.rows.resize(media.lyrics.size());

    for (size_t i = 0; i < media.lyrics.size(); ++i) {
        const auto& ln = media.lyrics[i];
        auto& row = c.rows[i];
        row.wide_text = sb_utf8_to_wide(ln.text);

        if (ln.is_real_word_timing && !ln.words.empty() && fmt_nowrap) {
            row.use_word_slots = true;
            float wx = 0.0f;
            int sub_line = 0;
            row.word_slots.reserve(ln.words.size());
            for (const auto& w : ln.words) {
                CachedWordSlot slot{};
                slot.text = sb_utf8_to_wide(w.text);
                if (!slot.text.empty()) {
                    if (SUCCEEDED(dwrite->CreateTextLayout(slot.text.c_str(), static_cast<UINT32>(slot.text.size()),
                            fmt_nowrap.get(), 4000.0f, c.line_h, slot.layout.put())) && slot.layout) {
                        DWRITE_TEXT_METRICS tm{};
                        if (SUCCEEDED(slot.layout->GetMetrics(&tm))) {
                            slot.width = tm.widthIncludingTrailingWhitespace;
                        }
                    }
                }
                if (wx + slot.width > avail_w && wx > 0.0f && sub_line < 3) {
                    ++sub_line;
                    wx = 0.0f;
                }
                slot.x = wx;
                slot.y_off = static_cast<float>(sub_line) * c.line_h;
                wx += slot.width + space_w;
                row.word_slots.push_back(std::move(slot));
            }
            row.height = static_cast<float>(sub_line + 1) * c.line_h;
        } else if (fmt_wrap && !row.wide_text.empty()) {
            if (SUCCEEDED(dwrite->CreateTextLayout(row.wide_text.c_str(), static_cast<UINT32>(row.wide_text.size()),
                    fmt_wrap.get(), avail_w, 4000.0f, row.text_layout.put())) && row.text_layout) {
                DWRITE_TEXT_METRICS tm{};
                if (SUCCEEDED(row.text_layout->GetMetrics(&tm))) {
                    row.height = std::max(c.line_h, tm.height);
                } else {
                    row.height = c.line_h;
                }
            } else {
                row.height = c.line_h;
            }
        } else {
            row.height = c.line_h;
        }
        row.center_y = acc_y + row.height * 0.5f;
        acc_y += row.height + row_gap;
    }
    return c;
}

} // namespace

void standby_clear_media_layout_cache() {
    sb_lyrics_layout_cache() = CachedStandbyLyricsLayout{};
}

bool step_standby_lyrics_motion(
    IDWriteFactory* dwrite,
    float width_dip,
    float height_dip,
    const NotchMediaState& media,
    StandbyLyricsMotion& motion,
    uint64_t now_ms,
    uint64_t user_scroll_until_ms,
    float dt_sec
) {
    if (!media.has_media || media.lyrics.empty() || media.lyrics_instrumental) {
        motion.scroll_y.snap(0.0f);
        motion.prev_active_idx = -1;
        motion.curr_active_idx = -1;
        motion.line_trans_t = 1.0f;
        return false;
    }

    const auto& lay = ensure_lyrics_layout(dwrite, width_dip, height_dip, media);
    if (lay.rows.empty()) return false;

    const float max_scroll = std::max(0.0f, lay.rows.back().center_y);
    if (!media.lyrics_synced) {
        motion.prev_active_idx = -1;
        motion.curr_active_idx = -1;
        motion.line_trans_t = 1.0f;
        if (!motion.scroll_initialized) {
            motion.scroll_y.snap(0.0f);
            motion.scroll_initialized = true;
            return false;
        }
        motion.scroll_y.target = std::clamp(motion.scroll_y.target, 0.0f, max_scroll);
        return motion.scroll_y.step(dt_sec, SpringParams{ 125.0f, 22.8f, 1.0f });
    }

    double eff_t = media.position_sec + media.lyrics_offset_sec + 0.14;
    int active_idx = find_active_lyric_line_index(media.lyrics, eff_t);
    active_idx = std::clamp(active_idx, 0, static_cast<int>(lay.rows.size()) - 1);
    float target_y = lay.rows[static_cast<size_t>(active_idx)].center_y;

    bool moving = false;
    if (!motion.scroll_initialized) {
        motion.scroll_y.snap(target_y);
        motion.scroll_initialized = true;
        motion.prev_active_idx = active_idx;
        motion.curr_active_idx = active_idx;
        motion.line_trans_t = 1.0f;
        return false;
    }

    if (active_idx != motion.curr_active_idx) {
        motion.prev_active_idx = motion.curr_active_idx;
        motion.curr_active_idx = active_idx;
        motion.line_trans_t = 0.0f;
        moving = true;
    }
    if (motion.line_trans_t < 1.0f) {
        motion.line_trans_t = std::min(1.0f, motion.line_trans_t + dt_sec / 0.34f);
        moving = true;
    }

    if (now_ms >= user_scroll_until_ms) {
        motion.scroll_y.target = target_y;
    }
    // Critically damped gentle Apple-Music-style spring (zero jerk, zero overshoot)
    if (motion.scroll_y.step(dt_sec, SpringParams{ 125.0f, 22.8f, 1.0f })) {
        moving = true;
    }
    return moving;
}

void draw_standby_media_screen(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const StandbyDataState& data,
    const NotchMediaState& media,
    ID2D1Bitmap1* cover_bmp,
    ID2D1Bitmap1* blurred_bg_bmp,
    D2D1_COLOR_F dominant_tint,
    const StandbyLyricsMotion& lyrics_motion,
    const StandbyPalette& pal,
    const StandbyFrameInput& in,
    std::vector<StandbyHitZone>& hits
) {
    if (!dc || !dwrite) return;
    float a = in.alpha;
    bool is_id = data.is_id_lang;

    // Empty state
    if (!media.has_media || media.title.empty()) {
        float cx = in.width * 0.5f;
        float cy = in.height * 0.5f;
        D2D1_RECT_F ibox = D2D1::RectF(cx - 48.0f, cy - 104.0f, cx + 48.0f, cy - 8.0f);
        sb_fill_round_rect(dc, ibox, 28.0f, sb_with_alpha(pal.muted_chip_bg, a));
        sb_draw_icon(dc, StandbyIcon::Music, cx, cy - 56.0f, 38.0f, sb_with_alpha(pal.text_secondary, a), 2.0f);
        sb_draw_text(dc, dwrite, sb_utf8_to_wide(is_id ? "Tidak Ada Pemutaran Aktif" : "No Active Playback"),
            L"Segoe UI", 30.0f, DWRITE_FONT_WEIGHT_BOLD,
            D2D1::RectF(cx - 320.0f, cy + 12.0f, cx + 320.0f, cy + 54.0f),
            sb_with_alpha(pal.text_primary, a), DWRITE_TEXT_ALIGNMENT_CENTER);
        sb_draw_text(dc, dwrite, sb_utf8_to_wide(is_id ? "Putar lagu di Spotify, YouTube Music, atau browser untuk melihat sampul dan lirik di sini." : "Play a track in Spotify, YouTube Music, or your browser to see artwork and live lyrics here."),
            L"Segoe UI", 15.0f, DWRITE_FONT_WEIGHT_REGULAR,
            D2D1::RectF(cx - 220.0f, cy + 58.0f, cx + 220.0f, cy + 114.0f),
            sb_with_alpha(pal.text_secondary, a), DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_NEAR, false);
        return;
    }

    // 1. Ambient Backdrop (Day Mode only; Night Mode keeps pure OLED #000000)
    if (!pal.night) {
        D2D1_RECT_F full = D2D1::RectF(0.0f, 0.0f, in.width, in.height);
        winrt::com_ptr<ID2D1SolidColorBrush> base_br;
        if (SUCCEEDED(dc->CreateSolidColorBrush(D2D1::ColorF(0x07 / 255.0f, 0x07 / 255.0f, 0x09 / 255.0f, a), base_br.put())) && base_br) {
            dc->FillRectangle(full, base_br.get());
        }
        if (blurred_bg_bmp && !in.deep_eco) {
            // Preserve the artwork's native aspect ratio (object-fit: cover) so square/portrait covers never stretch horizontally
            D2D1_SIZE_F bsz = blurred_bg_bmp->GetSize();
            float bw = std::max(1.0f, bsz.width);
            float bh = std::max(1.0f, bsz.height);
            float target_w = in.width * 1.10f;
            float target_h = in.height * 1.10f;
            float scale = std::max(target_w / bw, target_h / bh);
            float draw_w = bw * scale;
            float draw_h = bh * scale;
            float dx = (in.width - draw_w) * 0.5f;
            float dy = (in.height - draw_h) * 0.5f;
            dc->PushAxisAlignedClip(full, D2D1_ANTIALIAS_MODE_ALIASED);
            dc->DrawBitmap(
                blurred_bg_bmp,
                D2D1::RectF(dx, dy, dx + draw_w, dy + draw_h),
                0.55f * a,
                D2D1_INTERPOLATION_MODE_HIGH_QUALITY_CUBIC
            );
            dc->PopAxisAlignedClip();
        }
        // Dominant-color radial glow at (26%, 48%)
        D2D1_GRADIENT_STOP rstops[3]{};
        rstops[0].position = 0.0f;
        rstops[0].color = D2D1::ColorF(dominant_tint.r, dominant_tint.g, dominant_tint.b, 0.52f * a);
        rstops[1].position = 0.56f;
        rstops[1].color = D2D1::ColorF(7.0f / 255.0f, 7.0f / 255.0f, 11.0f / 255.0f, 0.52f * a);
        rstops[2].position = 1.0f;
        rstops[2].color = D2D1::ColorF(4.0f / 255.0f, 4.0f / 255.0f, 8.0f / 255.0f, 0.80f * a);
        winrt::com_ptr<ID2D1GradientStopCollection> rgsc;
        winrt::com_ptr<ID2D1RadialGradientBrush> rbr;
        if (SUCCEEDED(dc->CreateGradientStopCollection(rstops, 3, rgsc.put())) && rgsc) {
            float rad = std::max(in.width, in.height) * 0.72f;
            D2D1_RADIAL_GRADIENT_BRUSH_PROPERTIES rgp = D2D1::RadialGradientBrushProperties(
                D2D1::Point2F(in.width * 0.26f, in.height * 0.48f), D2D1::Point2F(0.0f, 0.0f), rad, rad);
            if (SUCCEEDED(dc->CreateRadialGradientBrush(rgp, rgsc.get(), rbr.put())) && rbr) {
                dc->FillRectangle(full, rbr.get());
            }
        }
        // Vertical vignette
        D2D1_GRADIENT_STOP vstops[3]{};
        vstops[0].position = 0.0f;
        vstops[0].color = D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.34f * a);
        vstops[1].position = 0.45f;
        vstops[1].color = D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.08f * a);
        vstops[2].position = 1.0f;
        vstops[2].color = D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.44f * a);
        winrt::com_ptr<ID2D1GradientStopCollection> vgsc;
        winrt::com_ptr<ID2D1LinearGradientBrush> vbr;
        if (SUCCEEDED(dc->CreateGradientStopCollection(vstops, 3, vgsc.put())) && vgsc) {
            if (SUCCEEDED(dc->CreateLinearGradientBrush(
                D2D1::LinearGradientBrushProperties(D2D1::Point2F(0.0f, 0.0f), D2D1::Point2F(0.0f, in.height)),
                vgsc.get(), vbr.put())) && vbr) {
                dc->FillRectangle(full, vbr.get());
            }
        }
    }

    // 2. Balanced full-stage two-column layout with comfortable breathing room
    MediaStageLayout lo = compute_media_stage_layout(in.width, in.height);
    float safe_top = std::max(84.0f, in.height * 0.115f);
    float safe_bot = in.height - std::max(72.0f, in.height * 0.095f);
    float safe_h = std::max(280.0f, safe_bot - safe_top);
    float stage_cy = (safe_top + safe_bot) * 0.5f;

    // Left Column: Cover Art + Metadata + Transport
    float art_gap = std::clamp(in.height * 0.024f, 18.0f, 24.0f);
    float meta_ctrl_est = std::clamp(in.height * 0.22f, 168.0f, 198.0f);
    float max_art_h = std::min(in.height * 0.45f, std::max(200.0f, safe_h - meta_ctrl_est - art_gap - 12.0f));
    float max_art_w = lo.left_w * 0.84f;
    float art_sz = std::clamp(std::min(max_art_w, max_art_h), 205.0f, 420.0f);
    float art_rad = std::clamp(art_sz * 0.068f, 22.0f, 32.0f);

    float title_fs = std::clamp(art_sz * 0.068f, 21.0f, 28.0f);
    float artist_fs = std::clamp(art_sz * 0.043f, 15.0f, 18.5f);
    float play_r = std::clamp(art_sz * 0.072f, 25.0f, 30.0f);
    float title_row_h = title_fs * 1.28f;
    float artist_row_h = artist_fs * 1.40f;
    float bar_off_from_my = 18.0f + title_row_h + artist_row_h + 13.0f;
    float ctrl_off_from_bar = 32.0f + play_r;
    float meta_ctrl_h = bar_off_from_my + ctrl_off_from_bar + play_r;

    float ctrl_w = std::clamp(art_sz, 260.0f, lo.left_w * 0.92f);
    float col_cx = lo.left_l + lo.left_w * 0.5f;
    float block_h = art_sz + art_gap + meta_ctrl_h;
    float art_top = std::max(safe_top, stage_cy - block_h * 0.5f);
    float draw_art_sz = media.is_playing ? art_sz : (art_sz * 0.96f);
    D2D1_RECT_F art_rc = D2D1::RectF(
        col_cx - draw_art_sz * 0.5f,
        art_top + (art_sz - draw_art_sz) * 0.5f,
        col_cx + draw_art_sz * 0.5f,
        art_top + (art_sz + draw_art_sz) * 0.5f
    );

    if (!pal.night) {
        D2D1_RECT_F sh_rc = D2D1::RectF(art_rc.left + 4.0f, art_rc.top + 14.0f, art_rc.right + 4.0f, art_rc.bottom + 18.0f);
        sb_fill_round_rect(dc, sh_rc, art_rad + 2.0f, D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.32f * a));
    }

    if (cover_bmp) {
        D2D1_SIZE_F bmp_sz = cover_bmp->GetSize();
        if (bmp_sz.width > 0.5f && bmp_sz.height > 0.5f) {
            winrt::com_ptr<ID2D1BitmapBrush1> bbr;
            D2D1_BITMAP_BRUSH_PROPERTIES1 bbp = D2D1::BitmapBrushProperties1(
                D2D1_EXTEND_MODE_CLAMP,
                D2D1_EXTEND_MODE_CLAMP,
                D2D1_INTERPOLATION_MODE_LINEAR
            );
            float box_w = art_rc.right - art_rc.left;
            float box_h = art_rc.bottom - art_rc.top;
            float cover_scale = std::max(box_w / bmp_sz.width, box_h / bmp_sz.height);
            float ox = art_rc.left + (box_w - bmp_sz.width * cover_scale) * 0.5f;
            float oy = art_rc.top + (box_h - bmp_sz.height * cover_scale) * 0.5f;
            D2D1_BRUSH_PROPERTIES bp = D2D1::BrushProperties(
                pal.night ? 0.52f * a : a,
                D2D1::Matrix3x2F::Scale(cover_scale, cover_scale) * D2D1::Matrix3x2F::Translation(ox, oy)
            );
            if (SUCCEEDED(dc->CreateBitmapBrush(cover_bmp, &bbp, &bp, bbr.put())) && bbr) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(art_rc, art_rad, art_rad), bbr.get());
                if (pal.night) {
                    sb_fill_round_rect(dc, art_rc, art_rad, D2D1::ColorF(0.65f, 0.08f, 0.06f, 0.44f * a));
                }
            }
        }
    } else {
        sb_fill_round_rect(dc, art_rc, art_rad, sb_with_alpha(pal.muted_chip_bg, a));
        sb_draw_icon(dc, StandbyIcon::Music, col_cx, art_top + art_sz * 0.5f, std::clamp(art_sz * 0.20f, 64.0f, 96.0f), sb_with_alpha(pal.text_secondary, a), 2.0f);
    }
    sb_stroke_round_rect(dc, art_rc, art_rad,
        sb_with_alpha(pal.night ? pal.card_border : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.24f), a), 1.0f);

    float meta_l = col_cx - ctrl_w * 0.5f;
    float meta_r = col_cx + ctrl_w * 0.5f;
    float my = art_top + art_sz + art_gap;

    float eq_off = 0.0f;
    if (media.is_playing && !in.deep_eco) {
        sb_draw_eq_bars(dc, meta_l, my + 8.0f, 3.0f, 12.0f, in.anim_phase, true, sb_with_alpha(pal.text_primary, a));
        eq_off = 22.0f;
    }
    sb_draw_text(dc, dwrite, sb_utf8_to_wide(media.is_playing ? (is_id ? "SEDANG DIPUTAR" : "NOW PLAYING") : (is_id ? "DIJEDA" : "PAUSED")),
        L"Segoe UI", 11.5f, DWRITE_FONT_WEIGHT_BOLD,
        D2D1::RectF(meta_l + eq_off, my, meta_r, my + 16.0f), sb_with_alpha(pal.text_secondary, a));

    float title_y = my + 18.0f;
    sb_draw_text(dc, dwrite, sb_utf8_to_wide(media.title), L"Segoe UI", title_fs, DWRITE_FONT_WEIGHT_BOLD,
        D2D1::RectF(meta_l, title_y, meta_r, title_y + title_row_h), sb_with_alpha(pal.text_primary, a));
    float artist_y = title_y + title_row_h;
    sb_draw_text(dc, dwrite, sb_utf8_to_wide(media.artist), L"Segoe UI", artist_fs, DWRITE_FONT_WEIGHT_MEDIUM,
        D2D1::RectF(meta_l, artist_y, meta_r, artist_y + artist_row_h), sb_with_alpha(pal.text_secondary, a));

    // Seekbar (8px tall)
    float bar_y = my + bar_off_from_my;
    D2D1_RECT_F seek_rc = D2D1::RectF(meta_l, bar_y, meta_r, bar_y + 8.0f);
    float ratio = (media.duration_sec > 0.5) ? static_cast<float>(std::clamp(media.position_sec / media.duration_sec, 0.0, 1.0)) : 0.0f;
    D2D1_COLOR_F trk = pal.night ? pal.muted_chip_bg : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.18f);
    D2D1_COLOR_F fl = pal.night ? pal.text_primary : D2D1::ColorF(1.0f, 1.0f, 1.0f, 1.0f);
    sb_fill_round_rect(dc, seek_rc, 4.0f, sb_with_alpha(trk, a));
    sb_fill_round_rect(dc, D2D1::RectF(seek_rc.left, seek_rc.top, seek_rc.left + (seek_rc.right - seek_rc.left) * ratio, seek_rc.bottom), 4.0f, sb_with_alpha(fl, a));
    hits.push_back(StandbyHitZone{ D2D1::RectF(seek_rc.left, bar_y - 10.0f, seek_rc.right, bar_y + 18.0f), StandbyHitKind::MediaSeekBar, 0, "", 0.0 });

    sb_draw_text(dc, dwrite, sb_utf8_to_wide(format_media_mmss(media.position_sec)), L"Segoe UI", 12.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
        D2D1::RectF(meta_l, bar_y + 13.0f, meta_l + 68.0f, bar_y + 30.0f), sb_with_alpha(pal.text_secondary, a));
    sb_draw_text(dc, dwrite, sb_utf8_to_wide(format_media_mmss(media.duration_sec)), L"Segoe UI", 12.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
        D2D1::RectF(meta_r - 68.0f, bar_y + 13.0f, meta_r, bar_y + 30.0f), sb_with_alpha(pal.text_secondary, a), DWRITE_TEXT_ALIGNMENT_TRAILING);

    // Transport Controls
    float ctrl_cy = bar_y + ctrl_off_from_bar;
    float side_gap = play_r + 36.0f;
    D2D1_RECT_F prev_rc = D2D1::RectF(col_cx - side_gap - 24.0f, ctrl_cy - 24.0f, col_cx - side_gap + 24.0f, ctrl_cy + 24.0f);
    D2D1_RECT_F play_rc = D2D1::RectF(col_cx - play_r, ctrl_cy - play_r, col_cx + play_r, ctrl_cy + play_r);
    D2D1_RECT_F next_rc = D2D1::RectF(col_cx + side_gap - 24.0f, ctrl_cy - 24.0f, col_cx + side_gap + 24.0f, ctrl_cy + 24.0f);

    float skip_ico = std::clamp(play_r * 0.82f, 22.0f, 28.0f);
    sb_draw_icon(dc, StandbyIcon::SkipBack, (prev_rc.left + prev_rc.right) * 0.5f, ctrl_cy, skip_ico, sb_with_alpha(pal.text_primary, 0.85f * a), 2.0f);
    sb_fill_circle(dc, col_cx, ctrl_cy, play_r, sb_with_alpha(fl, a));
    sb_draw_icon(dc, media.is_playing ? StandbyIcon::Pause : StandbyIcon::Play, col_cx, ctrl_cy, std::clamp(play_r * 0.86f, 22.0f, 29.0f), D2D1::ColorF(0.0f, 0.0f, 0.0f, a), 2.1f);
    sb_draw_icon(dc, StandbyIcon::SkipForward, (next_rc.left + next_rc.right) * 0.5f, ctrl_cy, skip_ico, sb_with_alpha(pal.text_primary, 0.85f * a), 2.0f);

    hits.push_back(StandbyHitZone{ prev_rc, StandbyHitKind::MediaPrev, 0, "", 0.0 });
    hits.push_back(StandbyHitZone{ play_rc, StandbyHitKind::MediaPlayPause, 0, "", 0.0 });
    hits.push_back(StandbyHitZone{ next_rc, StandbyHitKind::MediaNext, 0, "", 0.0 });

    // 3. Right Column: Full-height Synced Word-Fill Lyrics Viewport
    D2D1_RECT_F lyr_vp = D2D1::RectF(lo.right_l, lo.lyr_top, lo.right_r, lo.lyr_bot);
    float lyr_h = lyr_vp.bottom - lyr_vp.top;

    if (media.lyrics.empty() || media.lyrics_instrumental) {
        const char* st_lbl = media.lyrics_loading
            ? (is_id ? "MENCARI LIRIK..." : "LOADING LYRICS...")
            : (media.lyrics_instrumental ? (is_id ? "INSTRUMENTAL" : "INSTRUMENTAL") : (is_id ? "LIRIK TIDAK TERSEDIA" : "NO LYRICS AVAILABLE"));
        sb_draw_text(dc, dwrite, sb_utf8_to_wide(st_lbl), L"Segoe UI", 13.0f, DWRITE_FONT_WEIGHT_BOLD,
            D2D1::RectF(lyr_vp.left, stage_cy - 34.0f, lyr_vp.right, stage_cy - 10.0f), sb_with_alpha(pal.text_secondary, a));
        std::string sub = !media.album.empty() ? media.album : media.artist;
        sb_draw_text(dc, dwrite, sb_utf8_to_wide(sub), L"Segoe UI", 28.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(lyr_vp.left, stage_cy - 2.0f, lyr_vp.right, stage_cy + 40.0f), sb_with_alpha(pal.text_primary, a));
        return;
    }

    const auto& lay = ensure_lyrics_layout(dwrite, in.width, in.height, media);
    double eff_t = media.position_sec + media.lyrics_offset_sec + 0.14;
    int active_idx = media.lyrics_synced ? find_active_lyric_line_index(media.lyrics, eff_t) : 0;
    int line_count = static_cast<int>(lay.rows.size());
    active_idx = (line_count > 0) ? std::clamp(active_idx, 0, line_count - 1) : 0;

    float lyrics_scroll_y = lyrics_motion.scroll_initialized
        ? lyrics_motion.scroll_y.position
        : ((active_idx < line_count) ? lay.rows[static_cast<size_t>(active_idx)].center_y : 0.0f);
    float trans_eased = ease_dock_out(std::clamp(lyrics_motion.line_trans_t, 0.0f, 1.0f));
    float vp_mid_y = lyr_vp.top + lyr_h * 0.45f;

    dc->PushAxisAlignedClip(lyr_vp, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    D2D1_MATRIX_3X2_F saved{};
    dc->GetTransform(&saved);

    winrt::com_ptr<ID2D1SolidColorBrush> draw_br;
    dc->CreateSolidColorBrush(pal.text_primary, draw_br.put());

    for (int i = 0; i < line_count; ++i) {
        const auto& row = lay.rows[static_cast<size_t>(i)];
        float rh = row.height;
        float row_cy = vp_mid_y + row.center_y - lyrics_scroll_y;
        if (row_cy < lyr_vp.top - rh || row_cy > lyr_vp.bottom + rh) continue;

        float edge_t = 1.0f;
        float fade_band = lyr_h * 0.16f;
        if (row_cy < lyr_vp.top + fade_band) {
            edge_t = std::clamp((row_cy - lyr_vp.top) / std::max(1.0f, fade_band), 0.0f, 1.0f);
        } else if (row_cy > lyr_vp.bottom - fade_band) {
            edge_t = std::clamp((lyr_vp.bottom - row_cy) / std::max(1.0f, fade_band), 0.0f, 1.0f);
        }

        const auto& line = media.lyrics[static_cast<size_t>(i)];
        bool is_curr = (media.lyrics_synced && i == active_idx);
        bool is_prev = (media.lyrics_synced && i == lyrics_motion.prev_active_idx && lyrics_motion.prev_active_idx != active_idx && trans_eased < 0.995f);

        float act_blend = is_curr ? (i == lyrics_motion.curr_active_idx ? trans_eased : 1.0f)
                                  : (is_prev ? (1.0f - trans_eased) : 0.0f);
        float rest_op = (i < active_idx) ? 0.36f : 0.54f;
        float base_op = rest_op + (1.0f - rest_op) * act_blend;
        float la = a * edge_t * base_op;
        if (la <= 0.01f) continue;

        float row_top = row_cy - rh * 0.5f;
        float sc = 1.0f + 0.032f * act_blend;
        if (act_blend > 0.002f) {
            dc->SetTransform(D2D1::Matrix3x2F::Scale(sc, sc, D2D1::Point2F(lyr_vp.left, row_cy)) * saved);
        } else {
            dc->SetTransform(saved);
        }

        D2D1_RECT_F row_rc = D2D1::RectF(lyr_vp.left, row_top, lyr_vp.right - 8.0f, row_top + rh);

        if (row.use_word_slots && draw_br) {
            D2D1_COLOR_F dim_c = pal.night
                ? D2D1::ColorF(1.0f, 69.0f / 255.0f, 58.0f / 255.0f, 0.40f * la)
                : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.36f * la);
            D2D1_COLOR_F lit_c = sb_with_alpha(pal.text_primary, la);
            double next_t = (i + 1 < line_count) ? media.lyrics[static_cast<size_t>(i + 1)].time_sec : (line.time_sec + 4.0);
            bool animate_words = is_curr && !in.deep_eco;
            bool past_line = (i < active_idx) && !is_prev;
            for (size_t wi = 0; wi < row.word_slots.size(); ++wi) {
                const auto& slot = row.word_slots[wi];
                if (!slot.layout) continue;
                D2D1_COLOR_F wc = lit_c;
                if (animate_words) {
                    double fb_end = (wi + 1 < line.words.size()) ? line.words[wi + 1].time_sec : next_t;
                    auto anim = compute_word_visual_anim(line.words[wi], fb_end, eff_t);
                    wc = lerp_sb_col(dim_c, lit_c, anim.color_t);
                } else if (!past_line && !is_prev) {
                    wc = sb_with_alpha(pal.night ? pal.text_secondary : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.72f), la);
                }
                draw_br->SetColor(wc);
                dc->DrawTextLayout(
                    D2D1::Point2F(lyr_vp.left + slot.x, row_top + slot.y_off),
                    slot.layout.get(),
                    draw_br.get(),
                    D2D1_DRAW_TEXT_OPTIONS_NO_SNAP
                );
            }
        } else if (row.text_layout && draw_br) {
            D2D1_COLOR_F col = (act_blend > 0.5f)
                ? sb_with_alpha(pal.text_primary, la)
                : lerp_sb_col(
                    sb_with_alpha(pal.night ? pal.text_secondary : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.72f), la),
                    sb_with_alpha(pal.text_primary, la),
                    act_blend
                  );
            draw_br->SetColor(col);
            dc->DrawTextLayout(
                D2D1::Point2F(lyr_vp.left, row_top),
                row.text_layout.get(),
                draw_br.get(),
                D2D1_DRAW_TEXT_OPTIONS_NO_SNAP
            );
        }

        if (media.lyrics_synced) {
            hits.push_back(StandbyHitZone{ row_rc, StandbyHitKind::MediaSeekLine, i, "", line.time_sec });
        }
    }

    dc->SetTransform(saved);
    dc->PopAxisAlignedClip();
}

} // namespace gili
