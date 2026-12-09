#include "notch/notch_media_queue_view.h"
#include "core/i18n.h"
#include "notch/notch_app_logos.h"
#include "notch/notch_idle_glyphs.h"
#include "notch/notch_lucide_icons.h"
#include "notch/notch_lyrics_inflate.h"

#include <Windows.h>
#include <wincodec.h>
#include <winrt/base.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <unordered_map>

namespace gili {

namespace {

constexpr float kHeaderH = 18.0f;
constexpr float kAppRowH = 42.0f;
constexpr float kHistLabelH = 16.0f;
constexpr float kHistRowH = 40.0f;

std::string lower_trim(const std::string& s) {
    size_t a = 0;
    while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    size_t b = s.size();
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    std::string out = s.substr(a, b - a);
    for (char& c : out) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return out;
}

std::wstring utf8_to_wide_queue(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return {};
    std::wstring out(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), out.data(), n);
    return out;
}

bool pt_in_qrect(const D2D1_RECT_F& r, float x, float y) {
    return x >= r.left && x <= r.right && y >= r.top && y <= r.bottom;
}

struct QueueThumbEntry {
    winrt::com_ptr<ID2D1Bitmap1> bmp;
    bool attempted = false;
};

std::unordered_map<ID2D1DeviceContext*, std::unordered_map<std::string, QueueThumbEntry>>& queue_thumb_cache() {
    static std::unordered_map<ID2D1DeviceContext*, std::unordered_map<std::string, QueueThumbEntry>> s_cache;
    return s_cache;
}

ID2D1Bitmap* load_cached_history_thumb(ID2D1DeviceContext* dc, const std::string& data_url) {
    if (!dc || data_url.size() < 32 || data_url.rfind("data:", 0) != 0) return nullptr;

    auto& bucket = queue_thumb_cache()[dc];
    if (bucket.size() > 24) bucket.clear();

    std::string key = data_url.substr(0, std::min<size_t>(96, data_url.size())) + "#" + std::to_string(data_url.size());
    auto& e = bucket[key];
    if (e.attempted) return e.bmp.get();
    e.attempted = true;
    e.bmp = nullptr;

    size_t comma = data_url.find(',');
    if (comma == std::string::npos) return nullptr;
    auto bytes = decode_base64_bytes(data_url.substr(comma + 1));
    if (bytes.size() < 64) return nullptr;

    winrt::com_ptr<IWICImagingFactory> wic;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(wic.put()))) || !wic) {
        return nullptr;
    }
    winrt::com_ptr<IWICStream> stream;
    winrt::com_ptr<IWICBitmapDecoder> dec;
    winrt::com_ptr<IWICBitmapFrameDecode> frame;
    winrt::com_ptr<IWICFormatConverter> conv;
    if (FAILED(wic->CreateStream(stream.put())) ||
        FAILED(stream->InitializeFromMemory(bytes.data(), static_cast<DWORD>(bytes.size()))) ||
        FAILED(wic->CreateDecoderFromStream(stream.get(), nullptr, WICDecodeMetadataCacheOnLoad, dec.put())) ||
        FAILED(dec->GetFrame(0, frame.put())) ||
        FAILED(wic->CreateFormatConverter(conv.put())) ||
        FAILED(conv->Initialize(frame.get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom))) {
        return nullptr;
    }
    D2D1_BITMAP_PROPERTIES1 bp = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_NONE,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)
    );
    dc->CreateBitmapFromWicBitmap(conv.get(), &bp, e.bmp.put());
    return e.bmp.get();
}

struct QueueLayout {
    D2D1_RECT_F header_rc{};
    D2D1_RECT_F app_row_rc{};
    D2D1_RECT_F open_btn_rc{};
    D2D1_RECT_F hist_header_rc{};
    float hist_list_top = 0.0f;
};

QueueLayout compute_queue_layout(const D2D1_RECT_F& rect) {
    QueueLayout lay{};
    lay.header_rc = D2D1::RectF(rect.left + 2.0f, rect.top, rect.right, rect.top + kHeaderH);
    float app_top = lay.header_rc.bottom + 4.0f;
    lay.app_row_rc = D2D1::RectF(rect.left, app_top, rect.right, app_top + kAppRowH);
    float btn_cy = (lay.app_row_rc.top + lay.app_row_rc.bottom) * 0.5f;
    lay.open_btn_rc = D2D1::RectF(lay.app_row_rc.right - 66.0f, btn_cy - 12.5f, lay.app_row_rc.right - 6.0f, btn_cy + 12.5f);
    float hh_top = lay.app_row_rc.bottom + 8.0f;
    lay.hist_header_rc = D2D1::RectF(rect.left + 2.0f, hh_top, rect.right, hh_top + kHistLabelH);
    lay.hist_list_top = lay.hist_header_rc.bottom + 3.0f;
    return lay;
}

} // namespace

void notch_clear_media_queue_cache() {
    queue_thumb_cache().clear();
}

void notch_clear_media_queue_cache_for_dc(ID2D1DeviceContext* dc) {
    if (!dc) return;
    queue_thumb_cache().erase(dc);
}

std::vector<const NotchQueueTrackItem*> collect_display_queue_history(const NotchMediaState& media) {
    std::vector<const NotchQueueTrackItem*> out;
    std::string cur_t = lower_trim(media.title);
    std::string cur_a = lower_trim(media.artist);
    for (const auto& item : media.queue_history) {
        if (item.title.empty()) continue;
        std::string it_t = lower_trim(item.title);
        std::string it_a = lower_trim(item.artist);
        if (!cur_t.empty() && it_t == cur_t && (it_a.empty() || cur_a.empty() || it_a == cur_a)) {
            continue;
        }
        out.push_back(&item);
        if (out.size() >= 10) break;
    }
    return out;
}

void draw_notch_media_queue_view(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& rect,
    const NotchMediaState& media,
    const NotchMediaInteraction& inter,
    bool is_light,
    float alpha
) {
    if (!dc || !dwrite || alpha <= 0.02f) return;

    QueueLayout lay = compute_queue_layout(rect);
    D2D1_COLOR_F fg = is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, alpha) : D2D1::ColorF(1, 1, 1, 0.96f * alpha);
    D2D1_COLOR_F sub = is_light ? D2D1::ColorF(0.18f, 0.22f, 0.30f, 0.62f * alpha) : D2D1::ColorF(1, 1, 1, 0.48f * alpha);
    D2D1_COLOR_F hdr_col = is_light ? D2D1::ColorF(0.18f, 0.22f, 0.30f, 0.60f * alpha) : D2D1::ColorF(1, 1, 1, 0.52f * alpha);

    // 1) Top Header: [Radio icon] APP SOURCE
    float hdr_cy = (lay.header_rc.top + lay.header_rc.bottom) * 0.5f;
    draw_lucide_icon(dc, LucideIcon::Radio, lay.header_rc.left + 6.5f, hdr_cy, 12.5f, hdr_col, 2.0f);
    draw_notch_text(dc, dwrite, trw(L"SUMBER APLIKASI", L"APP SOURCE"), L"Segoe UI", 10.0f, DWRITE_FONT_WEIGHT_BOLD,
        D2D1::RectF(lay.header_rc.left + 17.0f, lay.header_rc.top, lay.header_rc.right, lay.header_rc.bottom),
        hdr_col, DWRITE_TEXT_ALIGNMENT_LEADING);

    // 2) App Info Hub Row: [32x32 Brand Logo] [Spotify ● / Playing] [Open ↗]
    bool open_hov = (inter.hovered == NotchMediaHitZone::QueueOpenAppBtn);
    {
        winrt::com_ptr<ID2D1SolidColorBrush> row_bg;
        D2D1_COLOR_F rcol = is_light ? D2D1::ColorF(0, 0, 0, 0.04f * alpha) : D2D1::ColorF(1, 1, 1, 0.045f * alpha);
        if (SUCCEEDED(dc->CreateSolidColorBrush(rcol, row_bg.put())) && row_bg) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(lay.app_row_rc, 11.0f, 11.0f), row_bg.get());
        }
    }

    float app_cy = (lay.app_row_rc.top + lay.app_row_rc.bottom) * 0.5f;
    D2D1_RECT_F logo_rc = D2D1::RectF(lay.app_row_rc.left + 6.0f, app_cy - 16.0f, lay.app_row_rc.left + 38.0f, app_cy + 16.0f);
    std::string app_name = media.app_source.empty() ? "Media" : media.app_source;
    draw_notch_app_logo_box(dc, logo_rc, 8.0f, app_name, "music", false, alpha, true);

    float info_l = logo_rc.right + 9.0f;
    float info_r = lay.open_btn_rc.left - 8.0f;
    if (info_r > info_l + 20.0f) {
        std::wstring app_w = utf8_to_wide_queue(app_name);
        float name_w = measure_dwrite_text_width(dwrite, app_w, L"Segoe UI", 12.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD);
        draw_notch_text(dc, dwrite, app_w, L"Segoe UI", 12.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(info_l, app_cy - 15.0f, std::min(info_r - 10.0f, info_l + name_w + 4.0f), app_cy + 1.0f),
            fg, DWRITE_TEXT_ALIGNMENT_LEADING);

        // Live emerald status dot beside app name (1:1 MediaQueueView.tsx:332-336)
        float dot_x = std::min(info_r - 4.0f, info_l + name_w + 8.0f);
        float dot_y = app_cy - 6.5f;
        D2D1_COLOR_F dot_col = media.is_playing
            ? D2D1::ColorF(0.20f, 0.83f, 0.60f, alpha)
            : (is_light ? D2D1::ColorF(0.35f, 0.38f, 0.45f, 0.45f * alpha) : D2D1::ColorF(1, 1, 1, 0.40f * alpha));
        winrt::com_ptr<ID2D1SolidColorBrush> dot_br;
        if (SUCCEEDED(dc->CreateSolidColorBrush(dot_col, dot_br.put())) && dot_br) {
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(dot_x, dot_y), 3.0f, 3.0f), dot_br.get());
        }

        draw_notch_text(dc, dwrite, media.is_playing ? trw(L"Diputar", L"Playing") : trw(L"Terhubung", L"Connected"), L"Segoe UI", 10.5f, DWRITE_FONT_WEIGHT_NORMAL,
            D2D1::RectF(info_l, app_cy + 0.5f, info_r, app_cy + 15.0f), sub, DWRITE_TEXT_ALIGNMENT_LEADING);
    }

    // Direct [Open ↗] Button (bg-white/10 hover:bg-white/20 border-white/5 rounded-lg)
    {
        winrt::com_ptr<ID2D1SolidColorBrush> btn_bg, btn_brd;
        D2D1_COLOR_F bcol = open_hov
            ? (is_light ? D2D1::ColorF(0, 0, 0, 0.14f * alpha) : D2D1::ColorF(1, 1, 1, 0.20f * alpha))
            : (is_light ? D2D1::ColorF(0, 0, 0, 0.08f * alpha) : D2D1::ColorF(1, 1, 1, 0.11f * alpha));
        D2D1_COLOR_F brd = is_light ? D2D1::ColorF(0, 0, 0, 0.10f * alpha) : D2D1::ColorF(1, 1, 1, 0.08f * alpha);
        dc->CreateSolidColorBrush(bcol, btn_bg.put());
        dc->CreateSolidColorBrush(brd, btn_brd.put());
        if (btn_bg) dc->FillRoundedRectangle(D2D1::RoundedRect(lay.open_btn_rc, 8.0f, 8.0f), btn_bg.get());
        if (btn_brd) dc->DrawRoundedRectangle(D2D1::RoundedRect(lay.open_btn_rc, 8.0f, 8.0f), btn_brd.get(), 1.0f);

        float btn_cy = (lay.open_btn_rc.top + lay.open_btn_rc.bottom) * 0.5f;
        draw_notch_text(dc, dwrite, trw(L"Buka", L"Open"), L"Segoe UI", 10.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(lay.open_btn_rc.left + 8.0f, lay.open_btn_rc.top, lay.open_btn_rc.right - 20.0f, lay.open_btn_rc.bottom),
            fg, DWRITE_TEXT_ALIGNMENT_LEADING);
        draw_lucide_icon(dc, LucideIcon::ExternalLink, lay.open_btn_rc.right - 13.0f, btn_cy, 11.0f, fg, 2.0f);
    }

    // 3) Recently Played History or Centered Empty State (1:1 MediaQueueView.tsx:357-432)
    auto history = collect_display_queue_history(media);
    if (history.empty()) {
        float empty_cy = (lay.app_row_rc.bottom + rect.bottom) * 0.5f;
        D2D1_COLOR_F dim_ic = is_light ? D2D1::ColorF(0.18f, 0.22f, 0.30f, 0.24f * alpha) : D2D1::ColorF(1, 1, 1, 0.22f * alpha);
        D2D1_COLOR_F dim_tx = is_light ? D2D1::ColorF(0.18f, 0.22f, 0.30f, 0.45f * alpha) : D2D1::ColorF(1, 1, 1, 0.42f * alpha);
        draw_lucide_icon(dc, LucideIcon::Music2, (rect.left + rect.right) * 0.5f, empty_cy - 10.0f, 22.0f, dim_ic, 1.9f);
        draw_notch_text(dc, dwrite, trw(L"Belum ada riwayat putar", L"No recently played tracks yet"), L"Segoe UI", 11.5f, DWRITE_FONT_WEIGHT_MEDIUM,
            D2D1::RectF(rect.left + 4.0f, empty_cy + 6.0f, rect.right - 4.0f, empty_cy + 24.0f),
            dim_tx, DWRITE_TEXT_ALIGNMENT_CENTER);
        return;
    }

    float hh_cy = (lay.hist_header_rc.top + lay.hist_header_rc.bottom) * 0.5f;
    D2D1_COLOR_F hsub = is_light ? D2D1::ColorF(0.18f, 0.22f, 0.30f, 0.48f * alpha) : D2D1::ColorF(1, 1, 1, 0.42f * alpha);
    draw_lucide_icon(dc, LucideIcon::Clock, lay.hist_header_rc.left + 5.5f, hh_cy, 10.0f, hsub, 2.0f);
    draw_notch_text(dc, dwrite, trw(L"BARU DIPUTAR", L"RECENTLY PLAYED"), L"Segoe UI", 9.5f, DWRITE_FONT_WEIGHT_BOLD,
        D2D1::RectF(lay.hist_header_rc.left + 14.5f, lay.hist_header_rc.top, lay.hist_header_rc.right, lay.hist_header_rc.bottom),
        hsub, DWRITE_TEXT_ALIGNMENT_LEADING);

    D2D1_RECT_F list_clip = D2D1::RectF(rect.left, lay.hist_list_top, rect.right, rect.bottom);
    dc->PushAxisAlignedClip(list_clip, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

    float y = lay.hist_list_top - inter.queue_scroll_y;
    for (int i = 0; i < static_cast<int>(history.size()) && y < rect.bottom; ++i) {
        if (y + kHistRowH < lay.hist_list_top) {
            y += kHistRowH + 2.0f;
            continue;
        }
        const auto* item = history[static_cast<size_t>(i)];
        D2D1_RECT_F row_rc = D2D1::RectF(rect.left, y, rect.right, y + kHistRowH);
        bool is_replaying = (media.replaying_history_index == i);
        bool row_hov = (inter.hovered == NotchMediaHitZone::QueueHistoryItem || inter.hovered == NotchMediaHitZone::QueueHistoryOpenBtn) &&
                       (inter.hovered_queue_idx == i);

        if (row_hov || is_replaying) {
            winrt::com_ptr<ID2D1SolidColorBrush> hbr;
            D2D1_COLOR_F hc = is_replaying
                ? D2D1::ColorF(0.22f, 0.56f, 0.98f, (is_light ? 0.14f : 0.22f) * alpha)
                : (is_light ? D2D1::ColorF(0, 0, 0, 0.06f * alpha) : D2D1::ColorF(1, 1, 1, 0.08f * alpha));
            if (SUCCEEDED(dc->CreateSolidColorBrush(hc, hbr.put())) && hbr) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(row_rc, 10.0f, 10.0f), hbr.get());
            }
        }

        float rcy = (row_rc.top + row_rc.bottom) * 0.5f;
        D2D1_RECT_F trc = D2D1::RectF(row_rc.left + 6.0f, rcy - 15.0f, row_rc.left + 36.0f, rcy + 15.0f);

        ID2D1Bitmap* tbmp = load_cached_history_thumb(dc, item->album_art_data_url);
        if (tbmp) {
            D2D1_BITMAP_BRUSH_PROPERTIES1 bbp = D2D1::BitmapBrushProperties1(
                D2D1_EXTEND_MODE_CLAMP, D2D1_EXTEND_MODE_CLAMP, D2D1_INTERPOLATION_MODE_LINEAR
            );
            winrt::com_ptr<ID2D1BitmapBrush1> tbr;
            if (SUCCEEDED(dc->CreateBitmapBrush(tbmp, &bbp, nullptr, tbr.put())) && tbr) {
                D2D1_SIZE_F bsz = tbmp->GetSize();
                float sc = std::max(30.0f / std::max(1.0f, bsz.width), 30.0f / std::max(1.0f, bsz.height));
                tbr->SetTransform(
                    D2D1::Matrix3x2F::Translation(-bsz.width * 0.5f, -bsz.height * 0.5f) *
                    D2D1::Matrix3x2F::Scale(sc, sc) *
                    D2D1::Matrix3x2F::Translation((trc.left + trc.right) * 0.5f, rcy)
                );
                tbr->SetOpacity(alpha);
                dc->FillRoundedRectangle(D2D1::RoundedRect(trc, 7.0f, 7.0f), tbr.get());
            }
        } else {
            draw_notch_app_logo_box(dc, trc, 7.0f, app_name, "music", false, alpha * 0.9f, true);
        }

        if (row_hov) {
            winrt::com_ptr<ID2D1SolidColorBrush> scrim;
            if (SUCCEEDED(dc->CreateSolidColorBrush(D2D1::ColorF(0, 0, 0, 0.52f * alpha), scrim.put())) && scrim) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(trc, 7.0f, 7.0f), scrim.get());
            }
            draw_lucide_icon(dc, LucideIcon::Play, (trc.left + trc.right) * 0.5f + 1.0f, rcy, 12.0f, D2D1::ColorF(1, 1, 1, alpha), 2.1f);
        }

        float tl = trc.right + 9.0f;
        float tr = row_rc.right - (row_hov ? 40.0f : 26.0f);
        if (tr > tl + 16.0f) {
            D2D1_COLOR_F tcol = is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, (row_hov ? 1.0f : 0.88f) * alpha)
                                         : D2D1::ColorF(1, 1, 1, (row_hov ? 1.0f : 0.90f) * alpha);
            draw_notch_text(dc, dwrite, utf8_to_wide_queue(item->title), L"Segoe UI", 11.5f, DWRITE_FONT_WEIGHT_MEDIUM,
                D2D1::RectF(tl, rcy - 14.0f, tr, rcy + 1.0f), tcol, DWRITE_TEXT_ALIGNMENT_LEADING);
            draw_notch_text(dc, dwrite, utf8_to_wide_queue(item->artist.empty() ? app_name : item->artist), L"Segoe UI", 10.0f, DWRITE_FONT_WEIGHT_NORMAL,
                D2D1::RectF(tl, rcy + 0.5f, tr, rcy + 14.0f), sub, DWRITE_TEXT_ALIGNMENT_LEADING);
        }

        if (is_replaying) {
            D2D1_COLOR_F rep_c = D2D1::ColorF(0.38f, 0.68f, 1.0f, alpha);
            draw_lucide_icon(dc, LucideIcon::RotateCw, row_rc.right - 13.0f, rcy, 11.0f, rep_c, 2.2f);
        } else if (row_hov) {
            D2D1_COLOR_F ext_c = (inter.hovered == NotchMediaHitZone::QueueHistoryOpenBtn) ? fg : sub;
            draw_lucide_icon(dc, LucideIcon::ExternalLink, row_rc.right - 26.0f, rcy, 10.5f, ext_c, 2.0f);
            draw_lucide_icon(dc, LucideIcon::Play, row_rc.right - 11.0f, rcy, 9.5f, fg, 2.1f);
        } else {
            D2D1_COLOR_F idx_c = is_light ? D2D1::ColorF(0.22f, 0.25f, 0.32f, 0.36f * alpha) : D2D1::ColorF(1, 1, 1, 0.30f * alpha);
            std::wstring num_w = L"#" + std::to_wstring(i + 1);
            draw_notch_text(dc, dwrite, num_w, L"Segoe UI", 10.0f, DWRITE_FONT_WEIGHT_MEDIUM,
                D2D1::RectF(row_rc.right - 26.0f, row_rc.top, row_rc.right - 6.0f, row_rc.bottom), idx_c, DWRITE_TEXT_ALIGNMENT_TRAILING);
        }

        y += kHistRowH + 2.0f;
    }

    dc->PopAxisAlignedClip();
}

NotchMediaHitResult hit_test_notch_media_queue_view(
    const D2D1_RECT_F& rect,
    const NotchMediaState& media,
    float scroll_y,
    float x_dip,
    float y_dip
) {
    NotchMediaHitResult res{};
    QueueLayout lay = compute_queue_layout(rect);
    if (pt_in_qrect(lay.open_btn_rc, x_dip, y_dip)) {
        res.zone = NotchMediaHitZone::QueueOpenAppBtn;
        return res;
    }

    auto history = collect_display_queue_history(media);
    float y = lay.hist_list_top - scroll_y;
    for (int i = 0; i < static_cast<int>(history.size()) && y < rect.bottom; ++i) {
        if (y + kHistRowH < lay.hist_list_top) {
            y += kHistRowH + 2.0f;
            continue;
        }
        D2D1_RECT_F row_rc = D2D1::RectF(rect.left, std::max(lay.hist_list_top, y), rect.right, std::min(rect.bottom, y + kHistRowH));
        if (pt_in_qrect(row_rc, x_dip, y_dip)) {
            D2D1_RECT_F ext_rc = D2D1::RectF(row_rc.right - 36.0f, row_rc.top, row_rc.right - 18.0f, row_rc.bottom);
            res.zone = pt_in_qrect(ext_rc, x_dip, y_dip)
                ? NotchMediaHitZone::QueueHistoryOpenBtn
                : NotchMediaHitZone::QueueHistoryItem;
            res.queue_item_index = i;
            return res;
        }
        y += kHistRowH + 2.0f;
    }
    return res;
}

} // namespace gili
