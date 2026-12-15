#include "render/icon_cache.h"

#include <Windows.h>
#include <commctrl.h>
#include <commoncontrols.h>
#include <d2d1effects.h>
#include <shellapi.h>
#include <shobjidl.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <vector>

namespace gili {

namespace {

std::vector<uint8_t> decode_base64(const std::string& input) {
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
    int val = 0;
    int bits = -8;
    for (unsigned char c : input) {
        if (c == '=') break;
        int8_t d = kLut[c];
        if (d < 0) continue;
        val = (val << 6) | d;
        bits += 6;
        if (bits >= 0) {
            out.push_back(static_cast<uint8_t>((val >> bits) & 0xFF));
            bits -= 8;
        }
    }
    return out;
}

std::wstring utf8_to_wide(const std::string& s) {
    if (s.empty()) return {};
    int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    if (len <= 0) return {};
    std::wstring out(static_cast<size_t>(len), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), out.data(), len);
    return out;
}

D2D1_COLOR_F d2d_rgba(float r, float g, float b, float a) {
    return D2D1::ColorF(r, g, b, a);
}

D2D1_COLOR_F accent_alpha(const ColorF& c, float a) {
    return D2D1::ColorF(c.r, c.g, c.b, a);
}

void draw_vgrad_rrect(
    ID2D1DeviceContext* dc,
    const D2D1_ROUNDED_RECT& rr,
    D2D1_COLOR_F top_col,
    D2D1_COLOR_F bot_col
) {
    D2D1_GRADIENT_STOP stops[2] = { { 0.0f, top_col }, { 1.0f, bot_col } };
    winrt::com_ptr<ID2D1GradientStopCollection> sc;
    dc->CreateGradientStopCollection(stops, 2, sc.put());
    winrt::com_ptr<ID2D1LinearGradientBrush> br;
    if (sc) {
        dc->CreateLinearGradientBrush(
            D2D1::LinearGradientBrushProperties(
                D2D1::Point2F(rr.rect.left, rr.rect.top),
                D2D1::Point2F(rr.rect.right, rr.rect.bottom)
            ),
            sc.get(),
            br.put()
        );
    }
    if (br) dc->FillRoundedRectangle(rr, br.get());
}

} // namespace

bool IconCache::initialize() {
    if (wic_factory_) return true;
    HRESULT hr = CoCreateInstance(
        CLSID_WICImagingFactory,
        nullptr,
        CLSCTX_INPROC_SERVER,
        IID_PPV_ARGS(wic_factory_.put())
    );
    return SUCCEEDED(hr) && wic_factory_ != nullptr;
}

void IconCache::shutdown() {
    bitmaps_.clear();
    failed_keys_ms_.clear();
    owner_device_ = nullptr;
    wic_factory_ = nullptr;
    clear_ai_brand_logo_cache();
}

winrt::com_ptr<ID2D1Bitmap> IconCache::decode_data_url(ID2D1DeviceContext* dc, const std::string& data_url) {
    if (!wic_factory_ || !dc || data_url.empty()) return nullptr;
    size_t comma = data_url.find(',');
    std::string b64 = (comma != std::string::npos) ? data_url.substr(comma + 1) : data_url;

    auto bytes = decode_base64(b64);
    if (bytes.empty()) return nullptr;

    winrt::com_ptr<IWICStream> stream;
    if (FAILED(wic_factory_->CreateStream(stream.put())) || !stream) return nullptr;
    if (FAILED(stream->InitializeFromMemory(bytes.data(), static_cast<DWORD>(bytes.size())))) return nullptr;

    winrt::com_ptr<IWICBitmapDecoder> decoder;
    if (FAILED(wic_factory_->CreateDecoderFromStream(stream.get(), nullptr, WICDecodeMetadataCacheOnLoad, decoder.put())) || !decoder) {
        return nullptr;
    }
    winrt::com_ptr<IWICBitmapFrameDecode> frame;
    if (FAILED(decoder->GetFrame(0, frame.put())) || !frame) return nullptr;

    winrt::com_ptr<IWICFormatConverter> conv;
    if (FAILED(wic_factory_->CreateFormatConverter(conv.put())) || !conv) return nullptr;
    if (FAILED(conv->Initialize(
            frame.get(),
            GUID_WICPixelFormat32bppPBGRA,
            WICBitmapDitherTypeNone,
            nullptr,
            0.0,
            WICBitmapPaletteTypeCustom))) {
        return nullptr;
    }

    winrt::com_ptr<ID2D1Bitmap> bmp;
    dc->CreateBitmapFromWicBitmap(conv.get(), nullptr, bmp.put());
    return bmp;
}

winrt::com_ptr<ID2D1Bitmap> IconCache::extract_shell_icon(ID2D1DeviceContext* dc, const std::string& path) {
    if (!wic_factory_ || !dc || path.empty()) return nullptr;
    std::wstring wpath = utf8_to_wide(path);

    std::string low_path = path;
    for (char& c : low_path) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }

    // UWP/Store apps (shell:AppsFolder\<AUMID>) and modern shell items: extract crisp 64x64 icon via IShellItemImageFactory
    if (low_path.rfind("shell:appsfolder\\", 0) == 0) {
        winrt::com_ptr<IShellItemImageFactory> img_fac;
        if (SUCCEEDED(SHCreateItemFromParsingName(wpath.c_str(), nullptr, IID_PPV_ARGS(img_fac.put()))) && img_fac) {
            HBITMAP hbmp = nullptr;
            SIZE sz{ 64, 64 };
            HRESULT hr = img_fac->GetImage(sz, SIIGBF_ICONONLY | SIIGBF_BIGGERSIZEOK, &hbmp);
            if (FAILED(hr) || !hbmp) {
                hr = img_fac->GetImage(sz, SIIGBF_RESIZETOFIT | SIIGBF_BIGGERSIZEOK, &hbmp);
            }
            if (SUCCEEDED(hr) && hbmp) {
                winrt::com_ptr<IWICBitmap> wic_bmp;
                HRESULT whr = wic_factory_->CreateBitmapFromHBITMAP(hbmp, nullptr, WICBitmapUseAlpha, wic_bmp.put());
                DeleteObject(hbmp);
                if (SUCCEEDED(whr) && wic_bmp) {
                    winrt::com_ptr<IWICFormatConverter> conv;
                    if (SUCCEEDED(wic_factory_->CreateFormatConverter(conv.put())) && conv
                        && SUCCEEDED(conv->Initialize(
                            wic_bmp.get(), GUID_WICPixelFormat32bppPBGRA,
                            WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom))) {
                        winrt::com_ptr<ID2D1Bitmap> bmp;
                        dc->CreateBitmapFromWicBitmap(conv.get(), nullptr, bmp.put());
                        if (bmp) return bmp;
                    }
                }
            }
        }
        return nullptr;
    }

    // Never pass a WindowsApps/SystemApps package folder to SHGetFileInfoW: it returns a File Explorer folder icon.
    if (low_path.find("\\windowsapps\\") != std::string::npos
        || low_path.find("\\systemapps\\") != std::string::npos
        || low_path.find("/windowsapps/") != std::string::npos
        || low_path.find("/systemapps/") != std::string::npos) {
        DWORD attrs = GetFileAttributesW(wpath.c_str());
        if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0) {
            return nullptr;
        }
    }

    HICON hicon = nullptr;

    // Prefer crisp 48x48 SHIL_EXTRALARGE from system image list (matches windows_pinned_apps.rs)
    SHFILEINFOW sfi{};
    if (SHGetFileInfoW(wpath.c_str(), 0, &sfi, sizeof(sfi), SHGFI_SYSICONINDEX)) {
        winrt::com_ptr<IImageList> img_list;
        if (SUCCEEDED(SHGetImageList(SHIL_EXTRALARGE, IID_PPV_ARGS(img_list.put()))) && img_list) {
            img_list->GetIcon(sfi.iIcon, ILD_TRANSPARENT, &hicon);
        }
    }
    if (!hicon) {
        if (!SHGetFileInfoW(wpath.c_str(), 0, &sfi, sizeof(sfi), SHGFI_ICON | SHGFI_LARGEICON) || !sfi.hIcon) {
            return nullptr;
        }
        hicon = sfi.hIcon;
    }

    winrt::com_ptr<IWICBitmap> wic_bmp;
    HRESULT hr = wic_factory_->CreateBitmapFromHICON(hicon, wic_bmp.put());
    DestroyIcon(hicon);
    if (FAILED(hr) || !wic_bmp) return nullptr;

    winrt::com_ptr<IWICFormatConverter> conv;
    if (FAILED(wic_factory_->CreateFormatConverter(conv.put())) || !conv) return nullptr;
    if (FAILED(conv->Initialize(
            wic_bmp.get(),
            GUID_WICPixelFormat32bppPBGRA,
            WICBitmapDitherTypeNone,
            nullptr,
            0.0,
            WICBitmapPaletteTypeCustom))) {
        return nullptr;
    }

    winrt::com_ptr<ID2D1Bitmap> bmp;
    dc->CreateBitmapFromWicBitmap(conv.get(), nullptr, bmp.put());
    return bmp;
}

winrt::com_ptr<ID2D1Bitmap> IconCache::extract_window_icon(ID2D1DeviceContext* dc, int64_t hwnd_val) {
    if (!wic_factory_ || !dc || hwnd_val == 0) return nullptr;
    HWND hwnd = reinterpret_cast<HWND>(hwnd_val);
    if (!IsWindow(hwnd)) return nullptr;

    HICON hicon = nullptr;
    DWORD_PTR res = 0;
    if (SendMessageTimeoutW(hwnd, WM_GETICON, ICON_BIG, 0, SMTO_ABORTIFHUNG, 60, &res) && res != 0) {
        hicon = reinterpret_cast<HICON>(res);
    }
    if (!hicon && SendMessageTimeoutW(hwnd, WM_GETICON, ICON_SMALL2, 0, SMTO_ABORTIFHUNG, 60, &res) && res != 0) {
        hicon = reinterpret_cast<HICON>(res);
    }
    if (!hicon) {
        hicon = reinterpret_cast<HICON>(GetClassLongPtrW(hwnd, GCLP_HICON));
    }
    if (!hicon) {
        hicon = reinterpret_cast<HICON>(GetClassLongPtrW(hwnd, GCLP_HICONSM));
    }
    if (!hicon) return nullptr;

    winrt::com_ptr<IWICBitmap> wic_bmp;
    if (FAILED(wic_factory_->CreateBitmapFromHICON(hicon, wic_bmp.put())) || !wic_bmp) return nullptr;

    winrt::com_ptr<IWICFormatConverter> conv;
    if (FAILED(wic_factory_->CreateFormatConverter(conv.put())) || !conv) return nullptr;
    if (FAILED(conv->Initialize(
            wic_bmp.get(),
            GUID_WICPixelFormat32bppPBGRA,
            WICBitmapDitherTypeNone,
            nullptr,
            0.0,
            WICBitmapPaletteTypeCustom))) {
        return nullptr;
    }

    winrt::com_ptr<ID2D1Bitmap> bmp;
    dc->CreateBitmapFromWicBitmap(conv.get(), nullptr, bmp.put());
    return bmp;
}

ID2D1Bitmap* IconCache::get_or_decode_icon(
    ID2D1DeviceContext* dc,
    const std::string& cache_key,
    const std::string& data_url,
    const std::string& fallback_exe_path,
    int64_t fallback_hwnd
) {
    if (!dc || cache_key.empty()) return nullptr;
    if (!wic_factory_ && !initialize()) return nullptr;

    winrt::com_ptr<ID2D1Device> cur_dev;
    dc->GetDevice(cur_dev.put());
    if (cur_dev.get() != owner_device_) {
        bitmaps_.clear();
        failed_keys_ms_.clear();
        data_url_hashes_.clear();
        owner_device_ = cur_dev.get();
    }

    const size_t data_hash = data_url.empty() ? 0 : std::hash<std::string>{}(data_url);
    auto hit_hash = data_url_hashes_.find(cache_key);
    const bool data_changed = (data_hash != 0 && (hit_hash == data_url_hashes_.end() || hit_hash->second != data_hash));

    auto it = bitmaps_.find(cache_key);
    if (it != bitmaps_.end()) {
        if (!data_changed) {
            return it->second.get();
        }
        bitmaps_.erase(it);
    }

    // Negative cache avoids re-running synchronous SendMessageTimeoutW / SHGetFileInfoW every frame for broken/hung icons
    const uint64_t now_ms = GetTickCount64();
    if (auto fit = failed_keys_ms_.find(cache_key); fit != failed_keys_ms_.end()) {
        if (!data_changed && (now_ms - fit->second < 8000)) {
            return nullptr;
        }
        failed_keys_ms_.erase(fit);
    }

    // Cap cache at 256 icons to keep VRAM tightly bounded
    if (bitmaps_.size() >= 256) {
        bitmaps_.clear();
        data_url_hashes_.clear();
    }
    if (failed_keys_ms_.size() >= 256) {
        failed_keys_ms_.clear();
    }

    winrt::com_ptr<ID2D1Bitmap> bmp;
    if (!data_url.empty()) {
        bmp = decode_data_url(dc, data_url);
    }
    bool prefer_hwnd_icon = fallback_exe_path.empty()
        || fallback_exe_path.find("WindowsApps") != std::string::npos
        || fallback_exe_path.find("ApplicationFrameHost") != std::string::npos;
    if (!bmp && prefer_hwnd_icon && fallback_hwnd != 0) {
        bmp = extract_window_icon(dc, fallback_hwnd);
    }
    if (!bmp && !fallback_exe_path.empty()) {
        bmp = extract_shell_icon(dc, fallback_exe_path);
    }
    if (!bmp && !prefer_hwnd_icon && fallback_hwnd != 0) {
        bmp = extract_window_icon(dc, fallback_hwnd);
    }
    if (!bmp) {
        failed_keys_ms_[cache_key] = now_ms;
        data_url_hashes_[cache_key] = data_hash;
        return nullptr;
    }

    ID2D1Bitmap* raw = bmp.get();
    bitmaps_.emplace(cache_key, std::move(bmp));
    data_url_hashes_[cache_key] = data_hash;
    return raw;
}

void draw_bitmap_with_color_matrix(
    ID2D1DeviceContext* dc,
    ID2D1Bitmap* bmp,
    const D2D1_RECT_F& icon_r,
    const D2D1_MATRIX_5X4_F& mat,
    D2D1_INTERPOLATION_MODE interp = D2D1_INTERPOLATION_MODE_LINEAR
) {
    static constexpr GUID kClsidD2D1ColorMatrix = {
        0x921f03d6, 0x641c, 0x47df, { 0x85, 0x2d, 0xb4, 0xbb, 0x61, 0x53, 0xae, 0x11 }
    };
    winrt::com_ptr<ID2D1Effect> eff;
    if (SUCCEEDED(dc->CreateEffect(kClsidD2D1ColorMatrix, eff.put())) && eff) {
        eff->SetInput(0, bmp);
        eff->SetValue(D2D1_COLORMATRIX_PROP_ALPHA_MODE, D2D1_COLORMATRIX_ALPHA_MODE_STRAIGHT);
        eff->SetValue(D2D1_COLORMATRIX_PROP_CLAMP_OUTPUT, TRUE);
        eff->SetValue(D2D1_COLORMATRIX_PROP_COLOR_MATRIX, mat);

        winrt::com_ptr<ID2D1Image> eff_img;
        eff->GetOutput(eff_img.put());
        D2D1_RECT_F bounds{};
        if (eff_img && SUCCEEDED(dc->GetImageLocalBounds(eff_img.get(), &bounds))) {
            float bw = bounds.right - bounds.left;
            float bh = bounds.bottom - bounds.top;
            if (bw > 0.5f && bh > 0.5f) {
                float sx = (icon_r.right - icon_r.left) / bw;
                float sy = (icon_r.bottom - icon_r.top) / bh;
                D2D1_MATRIX_3X2_F saved_xf;
                dc->GetTransform(&saved_xf);
                dc->SetTransform(
                    D2D1::Matrix3x2F::Translation(-bounds.left, -bounds.top)
                    * D2D1::Matrix3x2F::Scale(sx, sy)
                    * D2D1::Matrix3x2F::Translation(icon_r.left, icon_r.top)
                    * saved_xf
                );
                dc->DrawImage(eff_img.get(), interp);
                dc->SetTransform(saved_xf);
                return;
            }
        }
    }
    dc->DrawBitmap(bmp, icon_r, 1.0f, interp);
}

D2D1_MATRIX_5X4_F make_grayscale_contrast_matrix(float sat_keep, float contrast, float brightness) {
    // Blends identity with Rec.709 luminance, then applies contrast & brightness
    const float inv = 1.0f - sat_keep;
    const float lr = 0.2126f * inv;
    const float lg = 0.7152f * inv;
    const float lb = 0.0722f * inv;
    const float c = contrast * brightness;
    const float off = 0.5f * (1.0f - contrast) * brightness;
    return D2D1::Matrix5x4F(
        (lr + sat_keep) * c, lr * c, lr * c, 0.0f,
        lg * c, (lg + sat_keep) * c, lg * c, 0.0f,
        lb * c, lb * c, (lb + sat_keep) * c, 0.0f,
        0.0f, 0.0f, 0.0f, 1.0f,
        off, off, off, 0.0f
    );
}

D2D1_MATRIX_5X4_F make_accent_tint_matrix(const ColorF& accent) {
    // Exact iOS 18 Accent Tinted: convert glyph to crisp high-contrast luminance, then colorize with accentColor
    const float scale = 1.24f;
    const float lift = 0.08f;
    const float ar = std::clamp(accent.r, 0.08f, 1.0f);
    const float ag = std::clamp(accent.g, 0.08f, 1.0f);
    const float ab = std::clamp(accent.b, 0.08f, 1.0f);
    return D2D1::Matrix5x4F(
        0.2126f * ar * scale, 0.2126f * ag * scale, 0.2126f * ab * scale, 0.0f,
        0.7152f * ar * scale, 0.7152f * ag * scale, 0.7152f * ab * scale, 0.0f,
        0.0722f * ar * scale, 0.0722f * ag * scale, 0.0722f * ab * scale, 0.0f,
        0.0f, 0.0f, 0.0f, 1.0f,
        ar * lift, ag * lift, ab * lift, 0.0f
    );
}

void draw_diag_grad_rrect(
    ID2D1DeviceContext* dc,
    const D2D1_ROUNDED_RECT& rr,
    D2D1_COLOR_F c0,
    D2D1_COLOR_F c1,
    D2D1_COLOR_F c2
) {
    D2D1_GRADIENT_STOP stops[3] = { { 0.0f, c0 }, { 0.52f, c1 }, { 1.0f, c2 } };
    winrt::com_ptr<ID2D1GradientStopCollection> sc;
    dc->CreateGradientStopCollection(stops, 3, sc.put());
    winrt::com_ptr<ID2D1LinearGradientBrush> br;
    if (sc) {
        dc->CreateLinearGradientBrush(
            D2D1::LinearGradientBrushProperties(
                D2D1::Point2F(rr.rect.left, rr.rect.top),
                D2D1::Point2F(rr.rect.right, rr.rect.bottom)
            ),
            sc.get(),
            br.put()
        );
    }
    if (br) dc->FillRoundedRectangle(rr, br.get());
}

void IconCache::draw_themed_app_icon(
    ID2D1DeviceContext* dc,
    ID2D1Bitmap* bmp,
    const std::string& app_name,
    const RectF& tile_rect,
    const std::string& icon_theme,
    const ColorF& accent,
    bool is_light,
    bool is_curated_icon
) {
    if (!dc) return;
    const float sz = std::min(tile_rect.width, tile_rect.height);
    const float sq_r = std::max(5.0f, std::round(sz * 0.24f));
    const D2D1_RECT_F r = D2D1::RectF(
        tile_rect.x, tile_rect.y,
        tile_rect.x + tile_rect.width, tile_rect.y + tile_rect.height
    );

    float glyph_pad = 0.0f;
    float radius = sq_r;
    const bool is_unboxed = (icon_theme == "fluent" || icon_theme == "windows");

    // 14 Icon Themes matching StyledAppIcons.tsx & NavbarIconThemeCard.tsx 1:1
    if (icon_theme == "glass") {
        glyph_pad = sz * 0.17f;
        D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(r, sq_r, sq_r);
        // Subtle outer drop shadow
        winrt::com_ptr<ID2D1SolidColorBrush> sh;
        dc->CreateSolidColorBrush(d2d_rgba(0, 0, 0, is_light ? 0.12f : 0.30f), sh.put());
        if (sh) dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(r.left, r.top + 1.5f, r.right, r.bottom + 1.5f), sq_r, sq_r), sh.get());
        // 145deg frosted glass gradient
        draw_diag_grad_rrect(
            dc, rr,
            is_light ? d2d_rgba(1, 1, 1, 0.68f) : d2d_rgba(1, 1, 1, 0.28f),
            is_light ? d2d_rgba(1, 1, 1, 0.34f) : d2d_rgba(1, 1, 1, 0.08f),
            is_light ? d2d_rgba(0.92f, 0.94f, 0.98f, 0.50f) : d2d_rgba(1, 1, 1, 0.16f)
        );
        // Top 44% glossy specular lens reflection
        D2D1_ROUNDED_RECT top_glint = D2D1::RoundedRect(D2D1::RectF(r.left + 1.0f, r.top + 1.0f, r.right - 1.0f, r.top + sz * 0.46f), sq_r - 1.0f, sq_r - 1.0f);
        draw_vgrad_rrect(dc, top_glint, d2d_rgba(1, 1, 1, is_light ? 0.44f : 0.34f), d2d_rgba(1, 1, 1, 0.0f));
        winrt::com_ptr<ID2D1SolidColorBrush> br;
        dc->CreateSolidColorBrush(is_light ? d2d_rgba(1, 1, 1, 0.78f) : d2d_rgba(1, 1, 1, 0.32f), br.put());
        if (br) dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(r.left + 0.5f, r.top + 0.5f, r.right - 0.5f, r.bottom - 0.5f), sq_r, sq_r), br.get(), 1.0f);
    } else if (icon_theme == "ios") {
        if (is_curated_icon) {
            // Curated 3D macOS Sequoia .webp squircles already include their own sculpted squircle & depth (MacOSAppIcons.tsx:118)
            glyph_pad = 0.0f;
        } else {
            // Unmapped Windows .exe fallback: glossy Sequoia graphite tile (#3D3F46 -> #202227, MacOSAppIcons.tsx:128)
            glyph_pad = sz * 0.18f;
            const float mac_r = std::max(5.0f, std::round(sz * 0.225f));
            D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(r, mac_r, mac_r);
            winrt::com_ptr<ID2D1SolidColorBrush> sh;
            dc->CreateSolidColorBrush(d2d_rgba(0, 0, 0, is_light ? 0.18f : 0.36f), sh.put());
            if (sh) dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(r.left, r.top + 1.5f, r.right, r.bottom + 1.5f), mac_r, mac_r), sh.get());
            draw_vgrad_rrect(
                dc, rr,
                d2d_rgba(0x3D / 255.0f, 0x3F / 255.0f, 0x46 / 255.0f, 1.0f),
                d2d_rgba(0x20 / 255.0f, 0x22 / 255.0f, 0x27 / 255.0f, 1.0f)
            );
            D2D1_ROUNDED_RECT sheen = D2D1::RoundedRect(D2D1::RectF(r.left + 1.0f, r.top + 1.0f, r.right - 1.0f, r.top + sz * 0.45f), mac_r - 1.0f, mac_r - 1.0f);
            draw_vgrad_rrect(dc, sheen, d2d_rgba(1, 1, 1, 0.22f), d2d_rgba(1, 1, 1, 0.0f));
            winrt::com_ptr<ID2D1SolidColorBrush> bd;
            dc->CreateSolidColorBrush(d2d_rgba(1, 1, 1, 0.22f), bd.put());
            if (bd) dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(r.left + 0.5f, r.top + 0.5f, r.right - 0.5f, r.bottom - 0.5f), mac_r, mac_r), bd.get(), 1.0f);
        }
    } else if (icon_theme == "monochrome") {
        glyph_pad = sz * 0.17f;
        D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(r, sq_r, sq_r);
        winrt::com_ptr<ID2D1SolidColorBrush> bg, bd;
        dc->CreateSolidColorBrush(is_light ? d2d_rgba(0, 0, 0, 0.06f) : d2d_rgba(1, 1, 1, 0.08f), bg.put());
        dc->CreateSolidColorBrush(is_light ? d2d_rgba(0, 0, 0, 0.14f) : d2d_rgba(1, 1, 1, 0.16f), bd.put());
        if (bg) dc->FillRoundedRectangle(rr, bg.get());
        if (bd) dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(r.left + 0.5f, r.top + 0.5f, r.right - 0.5f, r.bottom - 0.5f), sq_r, sq_r), bd.get(), 1.0f);
    } else if (icon_theme == "tinted") {
        glyph_pad = sz * 0.17f;
        D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(r, sq_r, sq_r);
        draw_vgrad_rrect(
            dc, rr,
            is_light ? d2d_rgba(0.153f, 0.161f, 0.196f, 1.0f) : d2d_rgba(0.106f, 0.114f, 0.145f, 1.0f),
            is_light ? d2d_rgba(0.086f, 0.094f, 0.122f, 1.0f) : d2d_rgba(0.055f, 0.063f, 0.082f, 1.0f)
        );
        // Top radial accent glow matching radial-gradient(circle at 50% 25%, accent@26%, transparent 74%)
        D2D1_GRADIENT_STOP rad_stops[2] = {
            { 0.0f, accent_alpha(accent, is_light ? 0.24f : 0.30f) },
            { 1.0f, accent_alpha(accent, 0.0f) }
        };
        winrt::com_ptr<ID2D1GradientStopCollection> rsc;
        winrt::com_ptr<ID2D1RadialGradientBrush> rbr;
        if (SUCCEEDED(dc->CreateGradientStopCollection(rad_stops, 2, rsc.put())) && rsc) {
            dc->CreateRadialGradientBrush(
                D2D1::RadialGradientBrushProperties(
                    D2D1::Point2F((r.left + r.right) * 0.5f, r.top + sz * 0.25f),
                    D2D1::Point2F(0, 0), sz * 0.65f, sz * 0.65f
                ),
                rsc.get(), rbr.put()
            );
            if (rbr) dc->FillRoundedRectangle(rr, rbr.get());
        }
        winrt::com_ptr<ID2D1SolidColorBrush> bd;
        dc->CreateSolidColorBrush(accent_alpha(accent, 0.45f), bd.put());
        if (bd) dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(r.left + 0.5f, r.top + 0.5f, r.right - 0.5f, r.bottom - 0.5f), sq_r, sq_r), bd.get(), 1.0f);
    } else if (icon_theme == "circle") {
        glyph_pad = sz * 0.19f;
        radius = sz * 0.5f;
        D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(r, radius, radius);
        draw_vgrad_rrect(
            dc, rr,
            is_light ? d2d_rgba(1, 1, 1, 1.0f) : d2d_rgba(1, 1, 1, 0.20f),
            is_light ? d2d_rgba(0.925f, 0.933f, 0.953f, 1.0f) : d2d_rgba(1, 1, 1, 0.07f)
        );
        winrt::com_ptr<ID2D1SolidColorBrush> bd;
        dc->CreateSolidColorBrush(is_light ? d2d_rgba(0, 0, 0, 0.12f) : d2d_rgba(1, 1, 1, 0.24f), bd.put());
        if (bd) dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(r.left + 0.5f, r.top + 0.5f, r.right - 0.5f, r.bottom - 0.5f), radius, radius), bd.get(), 1.0f);
    } else if (icon_theme == "retro") {
        glyph_pad = sz * 0.17f;
        radius = std::max(2.0f, std::round(sz * 0.08f));
        D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(r, radius, radius);
        draw_vgrad_rrect(dc, rr, d2d_rgba(0.875f, 0.875f, 0.875f, 1.0f), d2d_rgba(0.753f, 0.761f, 0.784f, 1.0f));
        // Classic Win95 3D raised bevel: bright top+left, dark bottom+right
        winrt::com_ptr<ID2D1SolidColorBrush> hi, lo, bd;
        dc->CreateSolidColorBrush(d2d_rgba(1, 1, 1, 0.96f), hi.put());
        dc->CreateSolidColorBrush(d2d_rgba(0.357f, 0.369f, 0.40f, 0.95f), lo.put());
        dc->CreateSolidColorBrush(d2d_rgba(0, 0, 0, 0.55f), bd.put());
        if (hi) {
            dc->DrawLine(D2D1::Point2F(r.left + 1.5f, r.top + 1.5f), D2D1::Point2F(r.right - 1.5f, r.top + 1.5f), hi.get(), 1.5f);
            dc->DrawLine(D2D1::Point2F(r.left + 1.5f, r.top + 1.5f), D2D1::Point2F(r.left + 1.5f, r.bottom - 1.5f), hi.get(), 1.5f);
        }
        if (lo) {
            dc->DrawLine(D2D1::Point2F(r.left + 1.5f, r.bottom - 1.5f), D2D1::Point2F(r.right - 1.5f, r.bottom - 1.5f), lo.get(), 1.5f);
            dc->DrawLine(D2D1::Point2F(r.right - 1.5f, r.top + 1.5f), D2D1::Point2F(r.right - 1.5f, r.bottom - 1.5f), lo.get(), 1.5f);
        }
        if (bd) dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(r.left + 0.5f, r.top + 0.5f, r.right - 0.5f, r.bottom - 0.5f), radius, radius), bd.get(), 1.0f);
    } else if (icon_theme == "neon") {
        glyph_pad = sz * 0.17f;
        D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(r, sq_r, sq_r);
        // Outer neon halo glow
        winrt::com_ptr<ID2D1SolidColorBrush> halo, bg, inner_glow, bd;
        dc->CreateSolidColorBrush(accent_alpha(accent, 0.28f), halo.put());
        dc->CreateSolidColorBrush(is_light ? d2d_rgba(0.067f, 0.078f, 0.125f, 1.0f) : d2d_rgba(0.035f, 0.043f, 0.071f, 1.0f), bg.put());
        dc->CreateSolidColorBrush(accent_alpha(accent, 0.18f), inner_glow.put());
        dc->CreateSolidColorBrush(accent_alpha(accent, 0.98f), bd.put());
        if (halo) dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(r.left - 0.5f, r.top - 0.5f, r.right + 0.5f, r.bottom + 0.5f), sq_r + 1.0f, sq_r + 1.0f), halo.get(), 3.2f);
        if (bg) dc->FillRoundedRectangle(rr, bg.get());
        if (inner_glow) dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(r.left + 2.0f, r.top + 2.0f, r.right - 2.0f, r.bottom - 2.0f), std::max(2.0f, sq_r - 2.0f), std::max(2.0f, sq_r - 2.0f)), inner_glow.get(), 2.2f);
        if (bd) dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(r.left + 0.75f, r.top + 0.75f, r.right - 0.75f, r.bottom - 0.75f), sq_r, sq_r), bd.get(), 1.5f);
    } else if (icon_theme == "clay") {
        glyph_pad = sz * 0.17f;
        D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(r, sq_r, sq_r);
        winrt::com_ptr<ID2D1SolidColorBrush> sh, hi, lo;
        dc->CreateSolidColorBrush(is_light ? d2d_rgba(0.06f, 0.09f, 0.16f, 0.16f) : d2d_rgba(0, 0, 0, 0.42f), sh.put());
        dc->CreateSolidColorBrush(is_light ? d2d_rgba(1, 1, 1, 0.92f) : d2d_rgba(1, 1, 1, 0.16f), hi.put());
        dc->CreateSolidColorBrush(is_light ? d2d_rgba(0.58f, 0.64f, 0.72f, 0.34f) : d2d_rgba(0, 0, 0, 0.44f), lo.put());
        if (sh) dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(r.left + 1.0f, r.top + 2.0f, r.right + 1.0f, r.bottom + 2.0f), sq_r, sq_r), sh.get());
        draw_diag_grad_rrect(
            dc, rr,
            is_light ? d2d_rgba(0.969f, 0.976f, 0.988f, 1.0f) : d2d_rgba(0.153f, 0.169f, 0.220f, 1.0f),
            is_light ? d2d_rgba(0.930f, 0.945f, 0.968f, 1.0f) : d2d_rgba(0.125f, 0.138f, 0.184f, 1.0f),
            is_light ? d2d_rgba(0.894f, 0.910f, 0.941f, 1.0f) : d2d_rgba(0.098f, 0.110f, 0.149f, 1.0f)
        );
        // Tactile inner cushion rim
        if (hi) dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(r.left + 1.0f, r.top + 1.0f, r.right - 1.5f, r.bottom - 1.5f), sq_r - 0.5f, sq_r - 0.5f), hi.get(), 1.2f);
        if (lo) dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(r.left + 0.5f, r.top + 0.5f, r.right - 0.5f, r.bottom - 0.5f), sq_r, sq_r), lo.get(), 1.0f);
    } else if (icon_theme == "outline") {
        glyph_pad = sz * 0.17f;
        D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(r, sq_r, sq_r);
        winrt::com_ptr<ID2D1SolidColorBrush> bg, bd;
        dc->CreateSolidColorBrush(is_light ? d2d_rgba(0, 0, 0, 0.02f) : d2d_rgba(1, 1, 1, 0.03f), bg.put());
        dc->CreateSolidColorBrush(is_light ? d2d_rgba(0.06f, 0.09f, 0.16f, 0.30f) : d2d_rgba(1, 1, 1, 0.36f), bd.put());
        if (bg) dc->FillRoundedRectangle(rr, bg.get());
        if (bd) dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(r.left + 0.75f, r.top + 0.75f, r.right - 0.75f, r.bottom - 0.75f), sq_r, sq_r), bd.get(), 1.5f);
    } else if (icon_theme == "pastel") {
        glyph_pad = sz * 0.17f;
        D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(r, sq_r, sq_r);
        // Solid bright #f8fafc base so pastel stays bright & airy even over dark taskbar!
        winrt::com_ptr<ID2D1SolidColorBrush> base_bg, bd;
        dc->CreateSolidColorBrush(d2d_rgba(0.973f, 0.980f, 0.988f, 1.0f), base_bg.put());
        dc->CreateSolidColorBrush(accent_alpha(accent, 0.38f), bd.put());
        if (base_bg) dc->FillRoundedRectangle(rr, base_bg.get());
        draw_diag_grad_rrect(
            dc, rr,
            d2d_rgba(1, 1, 1, 0.92f),
            accent_alpha(accent, 0.12f),
            accent_alpha(accent, 0.28f)
        );
        if (bd) dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(r.left + 0.5f, r.top + 0.5f, r.right - 0.5f, r.bottom - 0.5f), sq_r, sq_r), bd.get(), 1.0f);
    } else if (icon_theme == "sticker") {
        glyph_pad = sz * 0.17f;
        D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(r, sq_r, sq_r);
        // Tactile 2px bottom sticker offset shadow (0 2px 0)
        winrt::com_ptr<ID2D1SolidColorBrush> sh, bg, bd;
        dc->CreateSolidColorBrush(is_light ? d2d_rgba(0.06f, 0.09f, 0.16f, 0.18f) : d2d_rgba(0, 0, 0, 0.58f), sh.put());
        dc->CreateSolidColorBrush(is_light ? d2d_rgba(1, 1, 1, 1.0f) : d2d_rgba(0.137f, 0.153f, 0.200f, 1.0f), bg.put());
        dc->CreateSolidColorBrush(is_light ? d2d_rgba(0.06f, 0.09f, 0.16f, 0.20f) : d2d_rgba(1, 1, 1, 0.24f), bd.put());
        if (sh) dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(r.left, r.top + 2.0f, r.right, r.bottom + 2.0f), sq_r, sq_r), sh.get());
        if (bg) dc->FillRoundedRectangle(rr, bg.get());
        if (bd) dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(r.left + 0.75f, r.top + 0.75f, r.right - 0.75f, r.bottom - 0.75f), sq_r, sq_r), bd.get(), 1.5f);
    } else if (icon_theme == "contrast") {
        glyph_pad = sz * 0.17f;
        D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(r, sq_r, sq_r);
        winrt::com_ptr<ID2D1SolidColorBrush> bg, bd;
        dc->CreateSolidColorBrush(is_light ? d2d_rgba(0.039f, 0.039f, 0.051f, 1.0f) : d2d_rgba(0.973f, 0.980f, 0.988f, 1.0f), bg.put());
        dc->CreateSolidColorBrush(is_light ? d2d_rgba(0, 0, 0, 0.92f) : d2d_rgba(1, 1, 1, 0.92f), bd.put());
        if (bg) dc->FillRoundedRectangle(rr, bg.get());
        if (bd) dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(r.left + 0.75f, r.top + 0.75f, r.right - 0.75f, r.bottom - 0.75f), sq_r, sq_r), bd.get(), 1.5f);
    }
    (void)is_unboxed;

    const D2D1_RECT_F icon_r = D2D1::RectF(
        r.left + glyph_pad,
        r.top + glyph_pad,
        r.right - glyph_pad,
        r.bottom - glyph_pad
    );

    if (bmp) {
        if (icon_theme == "monochrome") {
            auto mat = make_grayscale_contrast_matrix(0.0f, 1.22f, is_light ? 0.84f : 1.08f);
            draw_bitmap_with_color_matrix(dc, bmp, icon_r, mat);
        } else if (icon_theme == "tinted") {
            auto mat = make_accent_tint_matrix(accent);
            draw_bitmap_with_color_matrix(dc, bmp, icon_r, mat);
        } else if (icon_theme == "outline") {
            auto mat = make_grayscale_contrast_matrix(0.15f, 1.15f, is_light ? 0.90f : 1.06f);
            draw_bitmap_with_color_matrix(dc, bmp, icon_r, mat);
        } else if (icon_theme == "retro") {
            auto mat = make_grayscale_contrast_matrix(1.0f, 1.12f, 1.0f);
            draw_bitmap_with_color_matrix(dc, bmp, icon_r, mat, D2D1_INTERPOLATION_MODE_NEAREST_NEIGHBOR);
        } else if (icon_theme == "contrast") {
            auto mat = make_grayscale_contrast_matrix(1.15f, 1.18f, 1.0f);
            draw_bitmap_with_color_matrix(dc, bmp, icon_r, mat);
        } else {
            dc->DrawBitmap(bmp, icon_r, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
        }
    } else {
        uint32_t hash = 2166136261u;
        for (char c : app_name) {
            hash ^= static_cast<uint8_t>(c);
            hash *= 16777619u;
        }
        float hue_r = 0.28f + ((hash & 0xFF) / 255.0f) * 0.55f;
        float hue_g = 0.30f + (((hash >> 8) & 0xFF) / 255.0f) * 0.52f;
        float hue_b = 0.38f + (((hash >> 16) & 0xFF) / 255.0f) * 0.52f;
        winrt::com_ptr<ID2D1SolidColorBrush> fb;
        dc->CreateSolidColorBrush(d2d_rgba(hue_r, hue_g, hue_b, 0.92f), fb.put());
        if (fb) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(icon_r, 6.0f, 6.0f), fb.get());
        }
    }
}

namespace {

std::filesystem::path find_macos_icons_dir() {
    static bool searched = false;
    static std::filesystem::path cached;
    if (searched) return cached;
    searched = true;

    auto check_base = [](const std::filesystem::path& base) -> std::filesystem::path {
        std::error_code ec;
        const std::filesystem::path candidates[] = {
            base / "public" / "icons" / "macos",
            base / "dist" / "icons" / "macos",
            base / "icons" / "macos",
            base / "resources" / "icons" / "macos",
        };
        for (const auto& p : candidates) {
            if (std::filesystem::exists(p / "finder.webp", ec)) {
                return p;
            }
        }
        return {};
    };

    wchar_t exe_buf[MAX_PATH]{};
    GetModuleFileNameW(nullptr, exe_buf, MAX_PATH);
    std::filesystem::path cur = std::filesystem::path(exe_buf).parent_path();
    for (int i = 0; i < 6 && !cur.empty(); ++i) {
        auto found = check_base(cur);
        if (!found.empty()) {
            cached = found;
            return cached;
        }
        auto parent = cur.parent_path();
        if (parent == cur) break;
        cur = parent;
    }

    std::error_code ec;
    auto cwd = std::filesystem::current_path(ec);
    if (!ec) {
        auto found = check_base(cwd);
        if (!found.empty()) cached = found;
    }
    return cached;
}

bool contains_word_ci(const std::string& hay, const char* needle) {
    const size_t nlen = std::strlen(needle);
    if (nlen == 0 || hay.size() < nlen) return false;
    size_t pos = 0;
    while ((pos = hay.find(needle, pos)) != std::string::npos) {
        bool left_ok = (pos == 0) || !std::isalnum(static_cast<unsigned char>(hay[pos - 1]));
        size_t end = pos + nlen;
        bool right_ok = (end == hay.size()) || !std::isalnum(static_cast<unsigned char>(hay[end]));
        if (left_ok && right_ok) return true;
        pos += 1;
    }
    return false;
}

std::string resolve_macos_icon_slug_native(
    const std::string& app_id,
    const std::string& app_name,
    const std::string& target_path
) {
    auto normalize = [](const std::string& raw) {
        std::string out;
        out.reserve(raw.size());
        for (char c : raw) {
            unsigned char uc = static_cast<unsigned char>(c);
            if (c == '_' || c == '-' || c == '\\' || c == '/') out.push_back(' ');
            else out.push_back(static_cast<char>(std::tolower(uc)));
        }
        return out;
    };

    std::string exe_part;
    if (!target_path.empty()) {
        size_t slash = target_path.find_last_of("\\/");
        exe_part = (slash != std::string::npos) ? target_path.substr(slash + 1) : target_path;
    }

    auto match_text = [](const std::string& t) -> std::string {
        if (t.empty()) return {};
        if (contains_word_ci(t, "antigravity")) return "antigravity";
        if (contains_word_ci(t, "claude")) return "claude";
        if (contains_word_ci(t, "chatgpt") || contains_word_ci(t, "openai")) return "openai";
        if (contains_word_ci(t, "netflix")) return "netflix";
        if (t.find("youtube music") != std::string::npos || t.find("yt music") != std::string::npos || contains_word_ci(t, "ytm")) return "youtubemusic";
        if (contains_word_ci(t, "youtube")) return "youtube";
        if (contains_word_ci(t, "spotify")) return "spotify";
        if (contains_word_ci(t, "discord")) return "discord";
        if (contains_word_ci(t, "whatsapp")) return "whatsapp";
        if (contains_word_ci(t, "telegram")) return "telegram";
        if (contains_word_ci(t, "instagram")) return "instagram";
        if (contains_word_ci(t, "reddit")) return "reddit";
        if (contains_word_ci(t, "notion")) return "notion";
        if (contains_word_ci(t, "obsidian")) return "obsidian";
        if (contains_word_ci(t, "figma")) return "figma";
        if (contains_word_ci(t, "slack")) return "slack";
        if (contains_word_ci(t, "zoom")) return "zoom";
        if (t.find("teams") != std::string::npos) return "teams";
        if (t.find("obs studio") != std::string::npos || contains_word_ci(t, "obs64") || contains_word_ci(t, "obs32")) return "obs";
        if (contains_word_ci(t, "vlc")) return "vlc";
        if (contains_word_ci(t, "steam")) return "steam";
        if (contains_word_ci(t, "docker")) return "docker";
        if (contains_word_ci(t, "postman")) return "postman";
        if (contains_word_ci(t, "github")) return "github";
        if (t.find("android studio") != std::string::npos || contains_word_ci(t, "studio64")) return "androidstudio";
        if (contains_word_ci(t, "bitwarden")) return "bitwarden";
        if (contains_word_ci(t, "qbittorrent")) return "qbittorrent";
        if (contains_word_ci(t, "calc") || contains_word_ci(t, "calculator") || contains_word_ci(t, "calculatorapp") || contains_word_ci(t, "kalkulator")) return "calculator";
        if (contains_word_ci(t, "calendar") || contains_word_ci(t, "kalender")) return "calendar";
        if (contains_word_ci(t, "notepad") || contains_word_ci(t, "notes") || contains_word_ci(t, "catatan")) return "notes";
        if (contains_word_ci(t, "outlook") || contains_word_ci(t, "thunderbird") || contains_word_ci(t, "gmail") || contains_word_ci(t, "mail")) return "mail";
        if (contains_word_ci(t, "vscode") || t.find("visual studio code") != std::string::npos || t.find("code.exe") != std::string::npos) return "vscode";
        if (contains_word_ci(t, "terminal") || contains_word_ci(t, "windowsterminal") || contains_word_ci(t, "powershell") || contains_word_ci(t, "pwsh") || t.find("cmd.exe") != std::string::npos || t.find("wt.exe") != std::string::npos) return "terminal";
        if (contains_word_ci(t, "systemsettings") || contains_word_ci(t, "settings") || contains_word_ci(t, "pengaturan") || contains_word_ci(t, "setelan") || t.find("control panel") != std::string::npos) return "settings";
        if (contains_word_ci(t, "explorer") || t.find("file explorer") != std::string::npos || contains_word_ci(t, "finder")) return "finder";
        if (contains_word_ci(t, "brave")) return "brave";
        if (contains_word_ci(t, "msedge") || contains_word_ci(t, "edge")) return "edge";
        if (contains_word_ci(t, "firefox")) return "firefox";
        if (contains_word_ci(t, "opera")) return "opera";
        if (contains_word_ci(t, "vivaldi")) return "vivaldi";
        if (contains_word_ci(t, "chrome")) return "chrome";
        return {};
    };

    std::string id_low = normalize(app_id);
    std::string exe_low = normalize(exe_part);
    const bool is_pwa = (app_id.rfind("pwa_", 0) == 0)
        || (app_id.rfind("run_pwa_", 0) == 0)
        || (id_low.find(" crx ") != std::string::npos)
        || (exe_low == "msedge proxy.exe")
        || (exe_low == "chrome proxy.exe");

    if (is_pwa) {
        // Match only the web app's display name so unrecognized PWAs keep their own icon instead of becoming Edge/Chrome
        return match_text(normalize(app_name));
    }

    std::string direct = normalize(app_id + " " + app_name);
    std::string slug = match_text(direct);
    if (!slug.empty()) return slug;

    if (!exe_part.empty()) {
        slug = match_text(normalize(exe_part));
        if (!slug.empty()) return slug;
    }
    return {};
}

std::filesystem::path find_ai_assets_dir() {
    static bool searched = false;
    static std::filesystem::path cached;
    if (searched) return cached;
    searched = true;

    auto check_base = [](const std::filesystem::path& base) -> std::filesystem::path {
        std::error_code ec;
        const std::filesystem::path candidates[] = {
            base / "public" / "assets" / "ai",
            base / "dist" / "assets" / "ai",
            base / "assets" / "ai",
            base / "resources" / "assets" / "ai",
        };
        for (const auto& p : candidates) {
            if (std::filesystem::exists(p / "claude.png", ec)) {
                return p;
            }
        }
        return {};
    };

    wchar_t exe_buf[MAX_PATH]{};
    GetModuleFileNameW(nullptr, exe_buf, MAX_PATH);
    std::filesystem::path cur = std::filesystem::path(exe_buf).parent_path();
    for (int i = 0; i < 6 && !cur.empty(); ++i) {
        auto found = check_base(cur);
        if (!found.empty()) {
            cached = found;
            return cached;
        }
        auto parent = cur.parent_path();
        if (parent == cur) break;
        cur = parent;
    }

    std::error_code ec;
    auto cwd = std::filesystem::current_path(ec);
    if (!ec) {
        auto found = check_base(cwd);
        if (!found.empty()) cached = found;
    }
    return cached;
}

struct AiLogoCacheEntry {
    ID2D1Device* owner_dev = nullptr;
    winrt::com_ptr<ID2D1Bitmap1> bmp;
    bool attempted = false;
};

std::unordered_map<std::string, AiLogoCacheEntry>& ai_logo_cache() {
    static std::unordered_map<std::string, AiLogoCacheEntry> s_cache;
    return s_cache;
}

ID2D1Bitmap1* get_or_load_ai_logo(
    ID2D1DeviceContext* dc,
    const std::string& provider_id,
    bool invert_for_dark
) {
    if (!dc) return nullptr;
    winrt::com_ptr<ID2D1Device> dev;
    dc->GetDevice(dev.put());
    if (!dev) return nullptr;

    std::string fname = "antigravity.png";
    if (provider_id == "claude") fname = "claude.png";
    else if (provider_id == "codex" || provider_id == "openai") fname = "openai.png";

    bool do_invert = (fname == "openai.png" && invert_for_dark);
    std::string key = fname + (do_invert ? "|inv" : "|raw");

    auto& entry = ai_logo_cache()[key];
    if (entry.attempted && entry.owner_dev == dev.get()) {
        return entry.bmp.get();
    }
    entry.owner_dev = dev.get();
    entry.attempted = true;
    entry.bmp = nullptr;

    std::filesystem::path dir = find_ai_assets_dir();
    if (dir.empty()) return nullptr;
    std::filesystem::path full = dir / fname;
    std::error_code ec;
    if (!std::filesystem::exists(full, ec)) return nullptr;

    winrt::com_ptr<IWICImagingFactory> wic;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(wic.put()))) || !wic) {
        return nullptr;
    }
    winrt::com_ptr<IWICBitmapDecoder> decoder;
    if (FAILED(wic->CreateDecoderFromFilename(full.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnLoad, decoder.put())) || !decoder) {
        return nullptr;
    }
    winrt::com_ptr<IWICBitmapFrameDecode> frame;
    if (FAILED(decoder->GetFrame(0, frame.put())) || !frame) return nullptr;

    UINT w = 0, h = 0;
    if (FAILED(frame->GetSize(&w, &h)) || w == 0 || h == 0) return nullptr;

    winrt::com_ptr<IWICFormatConverter> conv;
    if (FAILED(wic->CreateFormatConverter(conv.put())) || !conv) return nullptr;

    if (!do_invert) {
        if (FAILED(conv->Initialize(frame.get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0.0f, WICBitmapPaletteTypeCustom))) {
            return nullptr;
        }
        D2D1_BITMAP_PROPERTIES1 props = D2D1::BitmapProperties1(
            D2D1_BITMAP_OPTIONS_NONE,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)
        );
        dc->CreateBitmapFromWicBitmap(conv.get(), &props, entry.bmp.put());
        return entry.bmp.get();
    }

    // Straight BGRA -> invert RGB (black OpenAI mark becomes crisp white) -> premultiply
    if (FAILED(conv->Initialize(frame.get(), GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0.0f, WICBitmapPaletteTypeCustom))) {
        return nullptr;
    }
    const UINT stride = w * 4;
    std::vector<uint8_t> pixels(static_cast<size_t>(stride) * h);
    if (FAILED(conv->CopyPixels(nullptr, stride, static_cast<UINT>(pixels.size()), pixels.data()))) {
        return nullptr;
    }
    for (size_t i = 0; i + 3 < pixels.size(); i += 4) {
        uint8_t a = pixels[i + 3];
        uint8_t b = static_cast<uint8_t>(255u - pixels[i + 0]);
        uint8_t g = static_cast<uint8_t>(255u - pixels[i + 1]);
        uint8_t r = static_cast<uint8_t>(255u - pixels[i + 2]);
        pixels[i + 0] = static_cast<uint8_t>((static_cast<uint32_t>(b) * a) / 255u);
        pixels[i + 1] = static_cast<uint8_t>((static_cast<uint32_t>(g) * a) / 255u);
        pixels[i + 2] = static_cast<uint8_t>((static_cast<uint32_t>(r) * a) / 255u);
    }

    D2D1_BITMAP_PROPERTIES1 props = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_NONE,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)
    );
    dc->CreateBitmap(D2D1::SizeU(w, h), pixels.data(), stride, &props, entry.bmp.put());
    return entry.bmp.get();
}

} // namespace

ID2D1Bitmap* IconCache::get_or_load_macos_curated_icon(
    ID2D1DeviceContext* dc,
    const std::string& app_id,
    const std::string& app_name,
    const std::string& target_path
) {
    if (!dc) return nullptr;
    if (!wic_factory_ && !initialize()) return nullptr;

    winrt::com_ptr<ID2D1Device> dev;
    dc->GetDevice(dev.put());
    if (dev.get() != owner_device_) {
        bitmaps_.clear();
        failed_keys_ms_.clear();
        owner_device_ = dev.get();
    }

    const std::string slug = resolve_macos_icon_slug_native(app_id, app_name, target_path);
    if (slug.empty()) return nullptr;

    const std::string cache_key = "macos_curated:" + slug;
    if (auto it = bitmaps_.find(cache_key); it != bitmaps_.end()) {
        return it->second.get();
    }
    if (failed_keys_ms_.find(cache_key) != failed_keys_ms_.end()) {
        return nullptr;
    }

    const std::filesystem::path dir = find_macos_icons_dir();
    if (dir.empty()) {
        failed_keys_ms_[cache_key] = GetTickCount64();
        return nullptr;
    }
    const std::filesystem::path file_path = dir / (slug + ".webp");
    std::error_code ec;
    if (!std::filesystem::exists(file_path, ec)) {
        failed_keys_ms_[cache_key] = GetTickCount64();
        return nullptr;
    }

    winrt::com_ptr<IWICBitmapDecoder> decoder;
    if (FAILED(wic_factory_->CreateDecoderFromFilename(
            file_path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnLoad, decoder.put())) || !decoder) {
        failed_keys_ms_[cache_key] = GetTickCount64();
        return nullptr;
    }
    winrt::com_ptr<IWICBitmapFrameDecode> frame;
    if (FAILED(decoder->GetFrame(0, frame.put())) || !frame) {
        failed_keys_ms_[cache_key] = GetTickCount64();
        return nullptr;
    }
    winrt::com_ptr<IWICFormatConverter> conv;
    if (FAILED(wic_factory_->CreateFormatConverter(conv.put())) || !conv) {
        failed_keys_ms_[cache_key] = GetTickCount64();
        return nullptr;
    }
    if (FAILED(conv->Initialize(
            frame.get(), GUID_WICPixelFormat32bppPBGRA,
            WICBitmapDitherTypeNone, nullptr, 0.0f, WICBitmapPaletteTypeCustom))) {
        failed_keys_ms_[cache_key] = GetTickCount64();
        return nullptr;
    }

    D2D1_BITMAP_PROPERTIES1 props = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_NONE,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)
    );
    winrt::com_ptr<ID2D1Bitmap1> bmp1;
    if (FAILED(dc->CreateBitmapFromWicBitmap(conv.get(), &props, bmp1.put())) || !bmp1) {
        failed_keys_ms_[cache_key] = GetTickCount64();
        return nullptr;
    }

    winrt::com_ptr<ID2D1Bitmap> base_bmp;
    if (FAILED(bmp1->QueryInterface(__uuidof(ID2D1Bitmap), base_bmp.put_void())) || !base_bmp) {
        failed_keys_ms_[cache_key] = GetTickCount64();
        return nullptr;
    }
    bitmaps_[cache_key] = base_bmp;
    return base_bmp.get();
}

bool draw_ai_brand_logo(
    ID2D1DeviceContext* dc,
    const std::string& provider_id,
    const D2D1_RECT_F& dst_rect,
    bool dark_surface,
    float opacity
) {
    if (!dc) return false;
    ID2D1Bitmap1* bmp = get_or_load_ai_logo(dc, provider_id, dark_surface);
    if (!bmp) return false;
    dc->DrawBitmap(
        bmp,
        dst_rect,
        std::clamp(opacity, 0.0f, 1.0f),
        D2D1_INTERPOLATION_MODE_HIGH_QUALITY_CUBIC
    );
    return true;
}

void clear_ai_brand_logo_cache() {
    ai_logo_cache().clear();
}

} // namespace gili
