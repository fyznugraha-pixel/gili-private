#include "notch/notch_media_panel.h"
#include "core/i18n.h"
#include "notch/notch_idle_glyphs.h"
#include "notch/notch_lucide_icons.h"
#include "notch/notch_lyrics_renderer.h"
#include "notch/notch_media_queue_view.h"

#include <winrt/base.h>

#include <algorithm>
#include <cmath>

namespace gili {

namespace {

struct MediaPanelRects {
    D2D1_RECT_F left_col{};
    D2D1_RECT_F right_col{};
    D2D1_RECT_F album_rc{};
    D2D1_RECT_F title_rc{};
    D2D1_RECT_F artist_rc{};
    D2D1_RECT_F viz_rc{};
    D2D1_RECT_F seek_hit_rc{};
    D2D1_RECT_F seek_bar_rc{};
    D2D1_RECT_F btn_lyrics{};
    D2D1_RECT_F btn_prev{};
    D2D1_RECT_F btn_play{};
    D2D1_RECT_F btn_next{};
    D2D1_RECT_F btn_pip{};
    D2D1_RECT_F vol_hit_rc{};
    D2D1_RECT_F vol_bar_rc{};
    float divider_x = 0.0f;
};

std::wstring utf8_to_wide_media(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return {};
    std::wstring out(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), out.data(), n);
    return out;
}

bool pt_in_rect(const D2D1_RECT_F& r, float x, float y) {
    return x >= r.left && x <= r.right && y >= r.top && y <= r.bottom;
}

MediaPanelRects compute_media_rects(const D2D1_RECT_F& content_rc) {
    MediaPanelRects r{};
    float pad_x = 14.0f;
    float pad_top = 4.0f;
    float pad_bot = 10.0f;
    float total_w = content_rc.right - content_rc.left;
    float left_w = std::min(308.0f, std::max(250.0f, total_w * 0.50f));

    r.left_col = D2D1::RectF(content_rc.left + pad_x, content_rc.top + pad_top, content_rc.left + pad_x + left_w, content_rc.bottom - pad_bot);
    r.divider_x = r.left_col.right + 12.0f;
    r.right_col = D2D1::RectF(r.divider_x + 12.0f, content_rc.top + pad_top, content_rc.right - pad_x, content_rc.bottom - pad_bot);

    // Top Row: 56x56 Album Art + Title/Artist + Live 5-bar Visualizer
    r.album_rc = D2D1::RectF(r.left_col.left, r.left_col.top, r.left_col.left + 56.0f, r.left_col.top + 56.0f);
    r.viz_rc = D2D1::RectF(r.left_col.right - 26.0f, r.left_col.top + 16.0f, r.left_col.right - 2.0f, r.left_col.top + 40.0f);
    r.title_rc = D2D1::RectF(r.album_rc.right + 12.0f, r.left_col.top + 8.0f, r.viz_rc.left - 8.0f, r.left_col.top + 28.0f);
    r.artist_rc = D2D1::RectF(r.album_rc.right + 12.0f, r.left_col.top + 29.0f, r.viz_rc.left - 8.0f, r.left_col.top + 46.0f);

    // Scrubber Row (vertically balanced between Album Art and Volume Slider)
    float vol_y = r.left_col.bottom - 10.0f;
    float ctrl_cy = vol_y - 34.0f;
    float seek_y = ctrl_cy - 30.0f;
    r.seek_hit_rc = D2D1::RectF(r.left_col.left + 38.0f, seek_y - 8.0f, r.left_col.right - 40.0f, seek_y + 8.0f);
    r.seek_bar_rc = D2D1::RectF(r.seek_hit_rc.left, seek_y - 2.5f, r.seek_hit_rc.right, seek_y + 2.5f);

    // Playback Controls Row (Lyrics | Prev | Play/Pause | Next | PiP)
    float cx = (r.left_col.left + r.left_col.right) * 0.5f;
    r.btn_lyrics = D2D1::RectF(r.left_col.left + 2.0f, ctrl_cy - 15.0f, r.left_col.left + 32.0f, ctrl_cy + 15.0f);
    r.btn_pip = D2D1::RectF(r.left_col.right - 32.0f, ctrl_cy - 15.0f, r.left_col.right - 2.0f, ctrl_cy + 15.0f);
    r.btn_play = D2D1::RectF(cx - 20.0f, ctrl_cy - 20.0f, cx + 20.0f, ctrl_cy + 20.0f);
    r.btn_prev = D2D1::RectF(cx - 64.0f, ctrl_cy - 18.0f, cx - 28.0f, ctrl_cy + 18.0f);
    r.btn_next = D2D1::RectF(cx + 28.0f, ctrl_cy - 18.0f, cx + 64.0f, ctrl_cy + 18.0f);

    // Volume Row
    r.vol_hit_rc = D2D1::RectF(r.left_col.left + 22.0f, vol_y - 8.0f, r.left_col.right - 2.0f, vol_y + 8.0f);
    r.vol_bar_rc = D2D1::RectF(r.vol_hit_rc.left, vol_y - 2.5f, r.vol_hit_rc.right, vol_y + 2.5f);

    return r;
}

} // namespace

void draw_notch_media_expanded_panel(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& content_rect,
    const NotchMediaState& media,
    const NotchMediaInteraction& inter,
    bool is_light,
    float alpha,
    ID2D1Bitmap1* cover_bitmap
) {
    if (!dc || !dwrite || alpha <= 0.02f) return;

    MediaPanelRects r = compute_media_rects(content_rect);
    D2D1_COLOR_F fg = is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, alpha) : D2D1::ColorF(1.0f, 1.0f, 1.0f, alpha);
    D2D1_COLOR_F sub = is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.55f * alpha) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.55f * alpha);

    // 1) Album Art 56x56 rounded card — renders crisp cover bitmap matching the blurred ambient backdrop
    bool drew_cover = false;
    if (cover_bitmap) {
        D2D1_BITMAP_BRUSH_PROPERTIES1 bbp = D2D1::BitmapBrushProperties1(
            D2D1_EXTEND_MODE_CLAMP, D2D1_EXTEND_MODE_CLAMP, D2D1_INTERPOLATION_MODE_LINEAR
        );
        winrt::com_ptr<ID2D1BitmapBrush1> cov_br;
        if (SUCCEEDED(dc->CreateBitmapBrush(cover_bitmap, &bbp, nullptr, cov_br.put())) && cov_br) {
            D2D1_SIZE_F bsz = cover_bitmap->GetSize();
            float cw = r.album_rc.right - r.album_rc.left;
            float ch = r.album_rc.bottom - r.album_rc.top;
            float sc = std::max(cw / std::max(1.0f, bsz.width), ch / std::max(1.0f, bsz.height));
            D2D1::Matrix3x2F xf =
                D2D1::Matrix3x2F::Translation(-bsz.width * 0.5f, -bsz.height * 0.5f) *
                D2D1::Matrix3x2F::Scale(sc, sc) *
                D2D1::Matrix3x2F::Translation((r.album_rc.left + r.album_rc.right) * 0.5f, (r.album_rc.top + r.album_rc.bottom) * 0.5f);
            cov_br->SetTransform(xf);
            cov_br->SetOpacity(alpha);
            dc->FillRoundedRectangle(D2D1::RoundedRect(r.album_rc, 12.0f, 12.0f), cov_br.get());
            drew_cover = true;
        }
    }
    if (!drew_cover) {
        // 1:1 MediaThumbnail.tsx:56-60 neutral fallback card with Music2 icon (no fake demo gradient)
        winrt::com_ptr<ID2D1SolidColorBrush> fb_bg;
        D2D1_COLOR_F bg_c = is_light ? D2D1::ColorF(0, 0, 0, 0.06f * alpha) : D2D1::ColorF(0.06f, 0.07f, 0.10f, 0.36f * alpha);
        if (SUCCEEDED(dc->CreateSolidColorBrush(bg_c, fb_bg.put())) && fb_bg) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(r.album_rc, 12.0f, 12.0f), fb_bg.get());
        }
        D2D1_COLOR_F ic_c = is_light ? D2D1::ColorF(0.02f, 0.41f, 0.63f, alpha) : D2D1::ColorF(0.22f, 0.74f, 0.97f, 0.90f * alpha);
        draw_lucide_icon(dc, LucideIcon::Music2, (r.album_rc.left + r.album_rc.right) * 0.5f, (r.album_rc.top + r.album_rc.bottom) * 0.5f, 24.0f, ic_c, 2.0f);
    }
    winrt::com_ptr<ID2D1SolidColorBrush> alb_border;
    if (SUCCEEDED(dc->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 0.16f * alpha), alb_border.put()))) {
        dc->DrawRoundedRectangle(D2D1::RoundedRect(r.album_rc, 12.0f, 12.0f), alb_border.get(), 1.0f);
    }

    // 2) Title (16px semibold) & Artist (13px medium)
    std::wstring title_w = utf8_to_wide_media(media.has_media ? media.title : tr("Tidak Diputar", "Not Playing"));
    std::wstring artist_w = utf8_to_wide_media(media.has_media ? media.artist : tr("Putar audio untuk kontrol", "Play audio to see controls"));
    draw_notch_text(dc, dwrite, title_w, L"Segoe UI", 15.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, r.title_rc, fg, DWRITE_TEXT_ALIGNMENT_LEADING);
    draw_notch_text(dc, dwrite, artist_w, L"Segoe UI", 12.5f, DWRITE_FONT_WEIGHT_MEDIUM, r.artist_rc, sub, DWRITE_TEXT_ALIGNMENT_LEADING);

    // 3) Live 4-bar Audio Visualizer when playing
    if (media.is_playing) {
        winrt::com_ptr<ID2D1SolidColorBrush> viz_br;
        if (SUCCEEDED(dc->CreateSolidColorBrush(D2D1::ColorF(0.95f, 0.36f, 0.56f, 0.95f * alpha), viz_br.put()))) {
            float cy = (r.viz_rc.top + r.viz_rc.bottom) * 0.5f;
            float total_w = 4.0f * 2.4f + 3.0f * 2.2f;
            float start_x = r.viz_rc.right - total_w;
            for (int i = 0; i < 4; ++i) {
                float amp = std::clamp(media.spectrum[static_cast<size_t>(i * 4)], 0.20f, 1.0f);
                float bh = 5.0f + amp * 13.0f;
                float bx = start_x + static_cast<float>(i) * 4.6f;
                dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(bx, cy - bh * 0.5f, bx + 2.4f, cy + bh * 0.5f), 1.2f, 1.2f), viz_br.get());
            }
        }
    }

    // 4) Interactive Scrubber + Elapsed / Remaining Timestamps
    double cur_pos = inter.is_seeking ? (static_cast<double>(inter.seek_ratio) * media.duration_sec) : media.position_sec;
    double rem_pos = std::max(0.0, media.duration_sec - cur_pos);
    float progress = (media.duration_sec > 0.01) ? std::clamp(static_cast<float>(cur_pos / media.duration_sec), 0.0f, 1.0f) : 0.0f;

    std::wstring elapsed_w = utf8_to_wide_media(format_media_mmss(cur_pos));
    std::wstring remain_w = L"-" + utf8_to_wide_media(format_media_mmss(rem_pos));
    draw_notch_text(dc, dwrite, elapsed_w, L"Segoe UI", 10.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
        D2D1::RectF(r.left_col.left, r.seek_hit_rc.top, r.seek_bar_rc.left - 4.0f, r.seek_hit_rc.bottom), sub, DWRITE_TEXT_ALIGNMENT_LEADING);
    draw_notch_text(dc, dwrite, remain_w, L"Segoe UI", 10.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
        D2D1::RectF(r.seek_bar_rc.right + 4.0f, r.seek_hit_rc.top, r.left_col.right, r.seek_hit_rc.bottom), sub, DWRITE_TEXT_ALIGNMENT_TRAILING);

    bool seek_hi = (inter.is_seeking || inter.hovered == NotchMediaHitZone::SeekBar);
    float bar_h = seek_hi ? 7.5f : 5.0f;
    float seek_cy = (r.seek_bar_rc.top + r.seek_bar_rc.bottom) * 0.5f;
    D2D1_RECT_F track_rc = D2D1::RectF(r.seek_bar_rc.left, seek_cy - bar_h * 0.5f, r.seek_bar_rc.right, seek_cy + bar_h * 0.5f);
    winrt::com_ptr<ID2D1SolidColorBrush> trk_br, fill_br;
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, (seek_hi ? 0.22f : 0.14f) * alpha) : D2D1::ColorF(1, 1, 1, (seek_hi ? 0.28f : 0.18f) * alpha), trk_br.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, alpha) : D2D1::ColorF(1, 1, 1, (seek_hi ? 1.0f : 0.85f) * alpha), fill_br.put());
    if (trk_br) dc->FillRoundedRectangle(D2D1::RoundedRect(track_rc, bar_h * 0.5f, bar_h * 0.5f), trk_br.get());
    if (fill_br && progress > 0.005f) {
        float fw = std::max(bar_h, (track_rc.right - track_rc.left) * progress);
        dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(track_rc.left, track_rc.top, track_rc.left + fw, track_rc.bottom), bar_h * 0.5f, bar_h * 0.5f), fill_br.get());
    }

    // 5) Playback Controls Row
    auto draw_circle_btn = [&](const D2D1_RECT_F& rc, bool active, bool hov, D2D1_COLOR_F active_bg) {
        float cx = (rc.left + rc.right) * 0.5f;
        float cy = (rc.top + rc.bottom) * 0.5f;
        float rad = (rc.right - rc.left) * 0.5f;
        D2D1_COLOR_F bg = active
            ? active_bg
            : (hov ? (is_light ? D2D1::ColorF(0, 0, 0, 0.12f * alpha) : D2D1::ColorF(1, 1, 1, 0.15f * alpha))
                   : (is_light ? D2D1::ColorF(0, 0, 0, 0.06f * alpha) : D2D1::ColorF(1, 1, 1, 0.08f * alpha)));
        winrt::com_ptr<ID2D1SolidColorBrush> br;
        if (SUCCEEDED(dc->CreateSolidColorBrush(bg, br.put()))) {
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), rad, rad), br.get());
        }
    };

    // Lyrics / Queue toggle button (Lucide MessageSquareQuote when lyrics active, ListMusic when off)
    draw_circle_btn(r.btn_lyrics, media.show_lyrics, inter.hovered == NotchMediaHitZone::ToggleLyrics,
        is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, alpha) : D2D1::ColorF(1, 1, 1, alpha));
    draw_lucide_icon(dc, media.show_lyrics ? LucideIcon::MessageSquareQuote : LucideIcon::ListMusic,
        (r.btn_lyrics.left + r.btn_lyrics.right) * 0.5f, (r.btn_lyrics.top + r.btn_lyrics.bottom) * 0.5f, 15.5f,
        media.show_lyrics ? (is_light ? D2D1::ColorF(1, 1, 1, alpha) : D2D1::ColorF(0.04f, 0.05f, 0.07f, alpha)) : fg, 2.0f);

    // Prev / Play-Pause / Next (Lucide SkipBack / Play / Pause / SkipForward)
    if (inter.hovered == NotchMediaHitZone::Prev) draw_circle_btn(r.btn_prev, false, true, fg);
    draw_lucide_icon(dc, LucideIcon::SkipBack, (r.btn_prev.left + r.btn_prev.right) * 0.5f, (r.btn_prev.top + r.btn_prev.bottom) * 0.5f, 20.0f,
        inter.hovered == NotchMediaHitZone::Prev ? fg : sub, 2.0f);

    if (inter.hovered == NotchMediaHitZone::PlayPause) draw_circle_btn(r.btn_play, false, true, fg);
    float play_cx = (r.btn_play.left + r.btn_play.right) * 0.5f;
    float play_cy = (r.btn_play.top + r.btn_play.bottom) * 0.5f;
    draw_lucide_icon(dc, media.is_playing ? LucideIcon::Pause : LucideIcon::Play,
        media.is_playing ? play_cx : play_cx + 1.0f, play_cy, 24.0f, fg, 2.0f);

    if (inter.hovered == NotchMediaHitZone::Next) draw_circle_btn(r.btn_next, false, true, fg);
    draw_lucide_icon(dc, LucideIcon::SkipForward, (r.btn_next.left + r.btn_next.right) * 0.5f, (r.btn_next.top + r.btn_next.bottom) * 0.5f, 20.0f,
        inter.hovered == NotchMediaHitZone::Next ? fg : sub, 2.0f);

    // MiniPlayer PiP button (Lucide PictureInPicture2)
    draw_circle_btn(r.btn_pip, media.miniplayer_open, inter.hovered == NotchMediaHitZone::ToggleMiniPlayer,
        D2D1::ColorF(0.22f, 0.74f, 0.97f, 0.24f * alpha));
    draw_lucide_icon(dc, LucideIcon::PictureInPicture2, (r.btn_pip.left + r.btn_pip.right) * 0.5f, (r.btn_pip.top + r.btn_pip.bottom) * 0.5f, 15.5f,
        media.miniplayer_open ? D2D1::ColorF(0.22f, 0.74f, 0.97f, alpha) : fg, 2.0f);

    // 6) Sleek Volume Slider (Lucide Volume2)
    float vol_cy = (r.vol_bar_rc.top + r.vol_bar_rc.bottom) * 0.5f;
    draw_lucide_icon(dc, LucideIcon::Volume2, r.left_col.left + 8.0f, vol_cy, 14.0f, sub, 2.0f);
    bool vol_hi = (inter.is_dragging_volume || inter.hovered == NotchMediaHitZone::VolumeBar);
    float vh = vol_hi ? 7.0f : 4.8f;
    D2D1_RECT_F vtrk = D2D1::RectF(r.vol_bar_rc.left, vol_cy - vh * 0.5f, r.vol_bar_rc.right, vol_cy + vh * 0.5f);
    winrt::com_ptr<ID2D1SolidColorBrush> vtrk_br, vfill_br;
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, (vol_hi ? 0.20f : 0.12f) * alpha) : D2D1::ColorF(1, 1, 1, (vol_hi ? 0.22f : 0.13f) * alpha), vtrk_br.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.85f * alpha) : D2D1::ColorF(1, 1, 1, (vol_hi ? 0.98f : 0.76f) * alpha), vfill_br.put());
    if (vtrk_br) dc->FillRoundedRectangle(D2D1::RoundedRect(vtrk, vh * 0.5f, vh * 0.5f), vtrk_br.get());
    float vpct = std::clamp(static_cast<float>(media.volume_pct) / 100.0f, 0.0f, 1.0f);
    if (vfill_br && vpct > 0.01f) {
        float vw = std::max(vh, (vtrk.right - vtrk.left) * vpct);
        dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(vtrk.left, vtrk.top, vtrk.left + vw, vtrk.bottom), vh * 0.5f, vh * 0.5f), vfill_br.get());
    }

    // 7) Subtle vertical gradient divider
    D2D1_GRADIENT_STOP div_stops[3] = {
        { 0.0f, D2D1::ColorF(1, 1, 1, 0.0f) },
        { 0.5f, is_light ? D2D1::ColorF(0, 0, 0, 0.14f * alpha) : D2D1::ColorF(1, 1, 1, 0.16f * alpha) },
        { 1.0f, D2D1::ColorF(1, 1, 1, 0.0f) }
    };
    winrt::com_ptr<ID2D1GradientStopCollection> div_gsc;
    winrt::com_ptr<ID2D1LinearGradientBrush> div_grad;
    if (SUCCEEDED(dc->CreateGradientStopCollection(div_stops, 3, div_gsc.put())) &&
        SUCCEEDED(dc->CreateLinearGradientBrush(
            D2D1::LinearGradientBrushProperties(D2D1::Point2F(r.divider_x, r.left_col.top), D2D1::Point2F(r.divider_x, r.left_col.bottom)),
            div_gsc.get(), div_grad.put()))) {
        dc->DrawLine(D2D1::Point2F(r.divider_x, r.left_col.top + 8.0f), D2D1::Point2F(r.divider_x, r.left_col.bottom - 8.0f), div_grad.get(), 1.0f);
    }

    // 8) Right Column: Synced Lyrics or App Source + Recently Played Queue (1:1 MediaQueueView.tsx)
    if (media.show_lyrics) {
        draw_notch_lyrics_view(dc, dwrite, r.right_col, media, inter, is_light, alpha);
    } else {
        draw_notch_media_queue_view(dc, dwrite, r.right_col, media, inter, is_light, alpha);
    }
}

NotchMediaHitResult hit_test_notch_media_panel(
    const D2D1_RECT_F& content_rect,
    const NotchMediaState& media,
    const NotchMediaInteraction& inter,
    float x_dip,
    float y_dip,
    IDWriteFactory* dwrite
) {
    MediaPanelRects r = compute_media_rects(content_rect);
    NotchMediaHitResult res{};

    if (media.show_lyrics && media.provider_dropdown_open) {
        return hit_test_notch_lyrics_view(r.right_col, media, inter, x_dip, y_dip, dwrite);
    }

    if (pt_in_rect(r.btn_lyrics, x_dip, y_dip)) { res.zone = NotchMediaHitZone::ToggleLyrics; return res; }
    if (pt_in_rect(r.btn_prev, x_dip, y_dip)) { res.zone = NotchMediaHitZone::Prev; return res; }
    if (pt_in_rect(r.btn_play, x_dip, y_dip)) { res.zone = NotchMediaHitZone::PlayPause; return res; }
    if (pt_in_rect(r.btn_next, x_dip, y_dip)) { res.zone = NotchMediaHitZone::Next; return res; }
    if (pt_in_rect(r.btn_pip, x_dip, y_dip)) { res.zone = NotchMediaHitZone::ToggleMiniPlayer; return res; }

    if (pt_in_rect(r.seek_hit_rc, x_dip, y_dip)) {
        res.zone = NotchMediaHitZone::SeekBar;
        res.bar_ratio = std::clamp((x_dip - r.seek_bar_rc.left) / std::max(1.0f, r.seek_bar_rc.right - r.seek_bar_rc.left), 0.0f, 1.0f);
        return res;
    }
    if (pt_in_rect(r.vol_hit_rc, x_dip, y_dip)) {
        res.zone = NotchMediaHitZone::VolumeBar;
        res.bar_ratio = std::clamp((x_dip - r.vol_bar_rc.left) / std::max(1.0f, r.vol_bar_rc.right - r.vol_bar_rc.left), 0.0f, 1.0f);
        return res;
    }
    if (pt_in_rect(r.right_col, x_dip, y_dip)) {
        if (media.show_lyrics) {
            auto lhit = hit_test_notch_lyrics_view(r.right_col, media, inter, x_dip, y_dip, dwrite);
            if (lhit.zone != NotchMediaHitZone::None) {
                return lhit;
            }
        } else {
            auto qhit = hit_test_notch_media_queue_view(r.right_col, media, inter.queue_scroll_y, x_dip, y_dip);
            if (qhit.zone != NotchMediaHitZone::None) {
                return qhit;
            }
        }
    }
    return res;
}

} // namespace gili
