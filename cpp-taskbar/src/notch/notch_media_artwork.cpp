#include "notch/notch_media_artwork.h"

#include <Windows.h>
#include <d2d1effects.h>
#include <wincodec.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace gili {

namespace {

constexpr GUID kClsidD2D1GaussianBlurLocal = {
    0x1feb6d69, 0x2fe6, 0x4ac9, { 0x8c, 0x58, 0x1d, 0x7f, 0x93, 0xe7, 0xa6, 0xa5 }
};
constexpr GUID kClsidD2D1SaturationLocal = {
    0x5cb2d9cf, 0x327d, 0x459f, { 0xa0, 0xce, 0x40, 0xc0, 0xb2, 0x08, 0x6b, 0xf7 }
};

std::wstring utf8_to_wide_art(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return {};
    std::wstring out(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), out.data(), n);
    return out;
}

std::vector<uint8_t> decode_base64_art(const std::string& input) {
    static const int8_t kLut[256] = {
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,62,-1,-1,-1,63,
        52,53,54,55,56,57,58,59,60,61,-1,-1,-1,-1,-1,-1,
        -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9,10,11,12,13,14,
        15,16,17,18,19,20,21,22,23,24,25,-1,-1,-1,-1,-1,
        -1,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,
        41,42,43,44,45,46,47,48,49,50,51,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
    };
    std::vector<uint8_t> out;
    out.reserve((input.size() * 3) / 4);
    uint32_t val = 0;
    int bits = -8;
    for (unsigned char c : input) {
        int8_t d = kLut[c];
        if (d < 0) continue;
        val = (val << 6) | static_cast<uint32_t>(d);
        bits += 6;
        if (bits >= 0) {
            out.push_back(static_cast<uint8_t>((val >> bits) & 0xFF));
            bits -= 8;
        }
    }
    return out;
}

uint32_t fnv1a_hash(const std::string& s) {
    uint32_t h = 2166136261u;
    for (unsigned char c : s) {
        h ^= c;
        h *= 16777619u;
    }
    return h;
}

} // namespace

void NotchMediaArtworkCache::clear() {
    cached_key_.clear();
    top_luma_ = 0.0f;
    bottom_luma_ = 0.0f;
    avg_luma_ = 0.0f;
    ambient_brush_ = nullptr;
    ambient_bmp_ = nullptr;
    cover_bmp_ = nullptr;
}

bool NotchMediaArtworkCache::load_cover_from_source(ID2D1DeviceContext* dc, const std::string& src) {
    if (!dc || src.empty()) return false;
    winrt::com_ptr<IWICImagingFactory> wic;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(wic.put()))) || !wic) {
        return false;
    }

    winrt::com_ptr<IWICBitmapDecoder> decoder;
    std::vector<uint8_t> decoded_bytes;
    winrt::com_ptr<IWICStream> mem_stream;

    if (src.rfind("data:", 0) == 0) {
        size_t comma = src.find(',');
        if (comma == std::string::npos) return false;
        decoded_bytes = decode_base64_art(src.substr(comma + 1));
        if (decoded_bytes.empty()) return false;
        if (FAILED(wic->CreateStream(mem_stream.put())) || !mem_stream) return false;
        if (FAILED(mem_stream->InitializeFromMemory(decoded_bytes.data(), static_cast<DWORD>(decoded_bytes.size())))) return false;
        if (FAILED(wic->CreateDecoderFromStream(mem_stream.get(), nullptr, WICDecodeMetadataCacheOnLoad, decoder.put())) || !decoder) {
            return false;
        }
    } else {
        std::wstring path_w = utf8_to_wide_art(src);
        if (path_w.empty()) return false;
        if (FAILED(wic->CreateDecoderFromFilename(path_w.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnLoad, decoder.put())) || !decoder) {
            return false;
        }
    }

    winrt::com_ptr<IWICBitmapFrameDecode> frame;
    if (FAILED(decoder->GetFrame(0, frame.put())) || !frame) return false;

    winrt::com_ptr<IWICFormatConverter> conv;
    if (FAILED(wic->CreateFormatConverter(conv.put())) || !conv) return false;
    if (FAILED(conv->Initialize(frame.get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom))) {
        return false;
    }

    D2D1_BITMAP_PROPERTIES1 bp{};
    bp.pixelFormat = D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED);
    bp.dpiX = 96.0f;
    bp.dpiY = 96.0f;
    bp.bitmapOptions = D2D1_BITMAP_OPTIONS_NONE;
    winrt::com_ptr<ID2D1Bitmap1> bmp;
    if (FAILED(dc->CreateBitmapFromWicBitmap(conv.get(), &bp, bmp.put())) || !bmp) return false;

    // Sample downscaled 16x16 grid once per track to compute top/bottom/overall perceived luminance
    top_luma_ = 0.0f;
    bottom_luma_ = 0.0f;
    avg_luma_ = 0.0f;
    winrt::com_ptr<IWICBitmapScaler> scaler;
    if (SUCCEEDED(wic->CreateBitmapScaler(scaler.put())) && scaler &&
        SUCCEEDED(scaler->Initialize(conv.get(), 16, 16, WICBitmapInterpolationModeFant))) {
        std::array<uint8_t, 16 * 16 * 4> px{};
        if (SUCCEEDED(scaler->CopyPixels(nullptr, 16 * 4, static_cast<UINT>(px.size()), px.data()))) {
            double top_sum = 0.0, bot_sum = 0.0, all_sum = 0.0;
            for (int y = 0; y < 16; ++y) {
                for (int x = 0; x < 16; ++x) {
                    const size_t idx = static_cast<size_t>((y * 16 + x) * 4);
                    const float a = static_cast<float>(px[idx + 3]) / 255.0f;
                    const float inv_a = (a > 0.01f) ? (1.0f / a) : 0.0f;
                    const float b = std::clamp((static_cast<float>(px[idx + 0]) / 255.0f) * inv_a, 0.0f, 1.0f);
                    const float g = std::clamp((static_cast<float>(px[idx + 1]) / 255.0f) * inv_a, 0.0f, 1.0f);
                    const float r = std::clamp((static_cast<float>(px[idx + 2]) / 255.0f) * inv_a, 0.0f, 1.0f);
                    const double l = (0.299 * r + 0.587 * g + 0.114 * b) * a;
                    all_sum += l;
                    if (y < 4) top_sum += l;
                    if (y >= 12) bot_sum += l;
                }
            }
            top_luma_ = static_cast<float>(top_sum / 64.0);
            bottom_luma_ = static_cast<float>(bot_sum / 64.0);
            avg_luma_ = static_cast<float>(all_sum / 256.0);
        }
    }

    cover_bmp_ = std::move(bmp);
    return true;
}

bool NotchMediaArtworkCache::build_procedural_cover(ID2D1DeviceContext* dc, const NotchMediaState& media) {
    if (!dc) return false;
    constexpr UINT32 kSize = 160;

    D2D1_BITMAP_PROPERTIES1 bp{};
    bp.pixelFormat = D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED);
    bp.dpiX = 96.0f;
    bp.dpiY = 96.0f;
    bp.bitmapOptions = D2D1_BITMAP_OPTIONS_TARGET;

    winrt::com_ptr<ID2D1Bitmap1> bmp;
    if (FAILED(dc->CreateBitmap(D2D1::SizeU(kSize, kSize), nullptr, 0, bp, bmp.put())) || !bmp) {
        return false;
    }

    // Track-seeded vibrant cover palette (default Midnight City = cosmic indigo -> neon magenta -> warm amber horizon)
    uint32_t h = fnv1a_hash(media.title + "|" + media.artist);
    int variant = (media.title.find("Midnight") != std::string::npos) ? 0 : static_cast<int>(h % 3u);

    D2D1_COLOR_F c_top = D2D1::ColorF(0.11f, 0.08f, 0.34f, 1.0f);
    D2D1_COLOR_F c_mid = D2D1::ColorF(0.46f, 0.14f, 0.62f, 1.0f);
    D2D1_COLOR_F c_bot = D2D1::ColorF(0.95f, 0.25f, 0.50f, 1.0f);
    D2D1_COLOR_F c_orb = D2D1::ColorF(1.00f, 0.62f, 0.28f, 0.92f);
    D2D1_COLOR_F c_accent = D2D1::ColorF(0.20f, 0.72f, 0.98f, 0.55f);

    if (variant == 1) {
        c_top = D2D1::ColorF(0.05f, 0.16f, 0.30f, 1.0f);
        c_mid = D2D1::ColorF(0.08f, 0.44f, 0.56f, 1.0f);
        c_bot = D2D1::ColorF(0.14f, 0.74f, 0.62f, 1.0f);
        c_orb = D2D1::ColorF(0.60f, 0.96f, 0.80f, 0.88f);
        c_accent = D2D1::ColorF(0.32f, 0.48f, 0.98f, 0.55f);
    } else if (variant == 2) {
        c_top = D2D1::ColorF(0.18f, 0.07f, 0.16f, 1.0f);
        c_mid = D2D1::ColorF(0.58f, 0.16f, 0.24f, 1.0f);
        c_bot = D2D1::ColorF(0.94f, 0.48f, 0.20f, 1.0f);
        c_orb = D2D1::ColorF(1.00f, 0.82f, 0.36f, 0.90f);
        c_accent = D2D1::ColorF(0.76f, 0.24f, 0.66f, 0.55f);
    }

    winrt::com_ptr<ID2D1Image> prev_target;
    dc->GetTarget(prev_target.put());

    dc->SetTarget(bmp.get());
    dc->BeginDraw();
    dc->SetUnitMode(D2D1_UNIT_MODE_DIPS);
    dc->SetDpi(96.0f, 96.0f);
    dc->SetTransform(D2D1::Matrix3x2F::Identity());
    dc->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

    // Rich 3-stop diagonal sky gradient
    D2D1_GRADIENT_STOP sky_stops[3] = {
        { 0.0f, c_top },
        { 0.52f, c_mid },
        { 1.0f, c_bot }
    };
    winrt::com_ptr<ID2D1GradientStopCollection> sky_gsc;
    winrt::com_ptr<ID2D1LinearGradientBrush> sky_br;
    if (SUCCEEDED(dc->CreateGradientStopCollection(sky_stops, 3, sky_gsc.put())) &&
        SUCCEEDED(dc->CreateLinearGradientBrush(
            D2D1::LinearGradientBrushProperties(D2D1::Point2F(0, 0), D2D1::Point2F(160, 160)),
            sky_gsc.get(), sky_br.put()))) {
        dc->FillRectangle(D2D1::RectF(0, 0, 160, 160), sky_br.get());
    }

    // Cool cyan radial aura top-left
    D2D1_GRADIENT_STOP aura_stops[2] = {
        { 0.0f, c_accent },
        { 1.0f, D2D1::ColorF(c_accent.r, c_accent.g, c_accent.b, 0.0f) }
    };
    winrt::com_ptr<ID2D1GradientStopCollection> aura_gsc;
    winrt::com_ptr<ID2D1RadialGradientBrush> aura_br;
    if (SUCCEEDED(dc->CreateGradientStopCollection(aura_stops, 2, aura_gsc.put())) &&
        SUCCEEDED(dc->CreateRadialGradientBrush(
            D2D1::RadialGradientBrushProperties(D2D1::Point2F(36, 36), D2D1::Point2F(0, 0), 86, 86),
            aura_gsc.get(), aura_br.put()))) {
        dc->FillRectangle(D2D1::RectF(0, 0, 160, 160), aura_br.get());
    }

    // Glowing sunset/moon orb lower-right
    D2D1_GRADIENT_STOP orb_stops[2] = {
        { 0.0f, c_orb },
        { 1.0f, D2D1::ColorF(c_orb.r, c_orb.g, c_orb.b, 0.0f) }
    };
    winrt::com_ptr<ID2D1GradientStopCollection> orb_gsc;
    winrt::com_ptr<ID2D1RadialGradientBrush> orb_br;
    if (SUCCEEDED(dc->CreateGradientStopCollection(orb_stops, 2, orb_gsc.put())) &&
        SUCCEEDED(dc->CreateRadialGradientBrush(
            D2D1::RadialGradientBrushProperties(D2D1::Point2F(108, 102), D2D1::Point2F(0, 0), 74, 74),
            orb_gsc.get(), orb_br.put()))) {
        dc->FillRectangle(D2D1::RectF(0, 0, 160, 160), orb_br.get());
    }

    // Crisp sun disc + subtle synthwave skyline silhouette along the bottom
    winrt::com_ptr<ID2D1SolidColorBrush> disc_br, sil_br;
    if (SUCCEEDED(dc->CreateSolidColorBrush(D2D1::ColorF(1.0f, 0.90f, 0.72f, 0.85f), disc_br.put()))) {
        dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(104, 96), 24, 24), disc_br.get());
    }
    if (SUCCEEDED(dc->CreateSolidColorBrush(D2D1::ColorF(0.05f, 0.04f, 0.12f, 0.78f), sil_br.put()))) {
        dc->FillRectangle(D2D1::RectF(0, 126, 160, 160), sil_br.get());
        dc->FillRectangle(D2D1::RectF(14, 108, 30, 128), sil_br.get());
        dc->FillRectangle(D2D1::RectF(36, 98, 54, 128), sil_br.get());
        dc->FillRectangle(D2D1::RectF(60, 112, 74, 128), sil_br.get());
        dc->FillRectangle(D2D1::RectF(122, 104, 138, 128), sil_br.get());
        dc->FillRectangle(D2D1::RectF(142, 114, 154, 128), sil_br.get());
    }

    HRESULT hr = dc->EndDraw();
    dc->SetTarget(prev_target.get());
    if (FAILED(hr)) return false;

    auto col_luma = [](const D2D1_COLOR_F& c) { return 0.299f * c.r + 0.587f * c.g + 0.114f * c.b; };
    top_luma_ = std::clamp(col_luma(c_top) * 0.7f + col_luma(c_accent) * 0.3f, 0.0f, 1.0f);
    bottom_luma_ = std::clamp(col_luma(c_bot) * 0.45f + 0.05f, 0.0f, 1.0f);
    avg_luma_ = std::clamp((top_luma_ + col_luma(c_mid) + bottom_luma_) / 3.0f, 0.0f, 1.0f);

    cover_bmp_ = std::move(bmp);
    return true;
}

bool NotchMediaArtworkCache::bake_ambient_mesh(ID2D1DeviceContext* dc) {
    if (!dc || !cover_bmp_) return false;
    D2D1_SIZE_F src_sz = cover_bmp_->GetSize();
    float sw = std::max(1.0f, src_sz.width);
    float sh = std::max(1.0f, src_sz.height);
    constexpr float kMaxDim = 384.0f;
    float fit = kMaxDim / std::max(sw, sh);
    const UINT32 amb_w = static_cast<UINT32>(std::clamp(std::round(sw * fit), 64.0f, kMaxDim));
    const UINT32 amb_h = static_cast<UINT32>(std::clamp(std::round(sh * fit), 64.0f, kMaxDim));

    D2D1_BITMAP_PROPERTIES1 bp{};
    bp.pixelFormat = D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED);
    bp.dpiX = 96.0f;
    bp.dpiY = 96.0f;
    bp.bitmapOptions = D2D1_BITMAP_OPTIONS_TARGET;

    // 1) Normalize cover art preserving its true aspect ratio so blur radius stays deterministic without stretching
    winrt::com_ptr<ID2D1Bitmap1> norm_bmp, amb_bmp;
    if (FAILED(dc->CreateBitmap(D2D1::SizeU(amb_w, amb_h), nullptr, 0, bp, norm_bmp.put())) || !norm_bmp) return false;
    if (FAILED(dc->CreateBitmap(D2D1::SizeU(amb_w, amb_h), nullptr, 0, bp, amb_bmp.put())) || !amb_bmp) return false;

    winrt::com_ptr<ID2D1Image> prev_target;
    dc->GetTarget(prev_target.put());

    dc->SetTarget(norm_bmp.get());
    dc->BeginDraw();
    dc->SetUnitMode(D2D1_UNIT_MODE_DIPS);
    dc->SetDpi(96.0f, 96.0f);
    dc->SetTransform(D2D1::Matrix3x2F::Identity());
    dc->Clear(D2D1::ColorF(0, 0, 0, 1));
    D2D1_RECT_F full_rc = D2D1::RectF(0.0f, 0.0f, static_cast<float>(amb_w), static_cast<float>(amb_h));
    dc->DrawBitmap(cover_bmp_.get(), &full_rc, 1.0f, D2D1_INTERPOLATION_MODE_LINEAR);
    if (FAILED(dc->EndDraw())) {
        dc->SetTarget(prev_target.get());
        return false;
    }

    // 2) Frosted album-art blur: sigma 9.0 at 384px (~17px on 680px panel) keeps recognizable cover artwork shapes without turning into flat gradient
    winrt::com_ptr<ID2D1Effect> blur_fx, sat_fx;
    bool fx_ok = false;
    if (SUCCEEDED(dc->CreateEffect(kClsidD2D1GaussianBlurLocal, blur_fx.put())) &&
        SUCCEEDED(dc->CreateEffect(kClsidD2D1SaturationLocal, sat_fx.put())) &&
        blur_fx && sat_fx) {
        blur_fx->SetInput(0, norm_bmp.get());
        blur_fx->SetValue(D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION, 9.0f);
        blur_fx->SetValue(D2D1_GAUSSIANBLUR_PROP_BORDER_MODE, D2D1_BORDER_MODE_HARD);
        blur_fx->SetValue(D2D1_GAUSSIANBLUR_PROP_OPTIMIZATION, D2D1_GAUSSIANBLUR_OPTIMIZATION_QUALITY);

        sat_fx->SetInputEffect(0, blur_fx.get());
        sat_fx->SetValue(D2D1_SATURATION_PROP_SATURATION, 1.45f);

        dc->SetTarget(amb_bmp.get());
        dc->BeginDraw();
        dc->SetUnitMode(D2D1_UNIT_MODE_DIPS);
        dc->SetDpi(96.0f, 96.0f);
        dc->SetTransform(D2D1::Matrix3x2F::Identity());
        dc->Clear(D2D1::ColorF(0, 0, 0, 0));
        dc->DrawImage(sat_fx.get(), D2D1::Point2F(0.0f, 0.0f), full_rc, D2D1_INTERPOLATION_MODE_LINEAR, D2D1_COMPOSITE_MODE_SOURCE_COPY);
        fx_ok = SUCCEEDED(dc->EndDraw());
    }
    dc->SetTarget(prev_target.get());
    if (!fx_ok) return false;

    D2D1_BITMAP_BRUSH_PROPERTIES1 bbp = D2D1::BitmapBrushProperties1(
        D2D1_EXTEND_MODE_CLAMP, D2D1_EXTEND_MODE_CLAMP, D2D1_INTERPOLATION_MODE_LINEAR
    );
    winrt::com_ptr<ID2D1BitmapBrush1> brush;
    if (FAILED(dc->CreateBitmapBrush(amb_bmp.get(), &bbp, nullptr, brush.put())) || !brush) {
        return false;
    }

    ambient_bmp_ = std::move(amb_bmp);
    ambient_brush_ = std::move(brush);
    return true;
}

void NotchMediaArtworkCache::ensure_ready(ID2D1DeviceContext* dc, const NotchMediaState& media, bool allow_procedural_demo) {
    if (!dc || !media.has_media) return;
    std::string key = !media.album_art_path.empty()
        ? ("src:" + media.album_art_path)
        : (allow_procedural_demo ? ("demo:" + media.title + "|" + media.artist) : ("none:" + media.title + "|" + media.artist));
    if (key == cached_key_) return;

    cover_bmp_ = nullptr;
    ambient_bmp_ = nullptr;
    ambient_brush_ = nullptr;

    bool loaded = false;
    if (!media.album_art_path.empty()) {
        loaded = load_cover_from_source(dc, media.album_art_path);
    }
    if (!loaded && allow_procedural_demo) {
        loaded = build_procedural_cover(dc, media);
    }
    if (loaded) {
        bake_ambient_mesh(dc);
    }
    cached_key_ = std::move(key);
}

void NotchMediaArtworkCache::draw_ambient_mesh(
    ID2D1DeviceContext* dc,
    ID2D1Geometry* fill_geo_dip,
    const D2D1_RECT_F& body_rect,
    bool is_light,
    bool is_translucent,
    float opacity_mult
) const {
    if (!dc || !fill_geo_dip || !ambient_brush_ || !ambient_bmp_ || opacity_mult <= 0.01f) return;

    // 112% span covers concave ears cleanly without over-zooming past the cover artwork's composition
    float bw = std::max(1.0f, body_rect.right - body_rect.left);
    float bh = std::max(1.0f, body_rect.bottom - body_rect.top);
    float span_w = bw * 1.12f;
    float span_h = bh * 1.12f;
    float cx = (body_rect.left + body_rect.right) * 0.5f;
    float cy = (body_rect.top + body_rect.bottom) * 0.5f;

    D2D1_SIZE_F bmp_sz = ambient_bmp_->GetSize();
    float scale = std::max(span_w / std::max(1.0f, bmp_sz.width), span_h / std::max(1.0f, bmp_sz.height));
    D2D1::Matrix3x2F xf =
        D2D1::Matrix3x2F::Translation(-bmp_sz.width * 0.5f, -bmp_sz.height * 0.5f) *
        D2D1::Matrix3x2F::Scale(scale, scale) *
        D2D1::Matrix3x2F::Translation(cx, cy);

    float base_opacity = is_light
        ? (is_translucent ? 0.48f : 0.40f)
        : (is_translucent ? 0.55f : 0.45f);

    ambient_brush_->SetTransform(xf);
    ambient_brush_->SetOpacity(std::clamp(base_opacity * opacity_mult, 0.0f, 1.0f));
    dc->FillGeometry(fill_geo_dip, ambient_brush_.get());
}

} // namespace gili
