#pragma once

#include "core/dock_items.h"
#include "core/types.h"

#include <d2d1_3.h>
#include <wincodec.h>
#include <winrt/base.h>

#include <string>
#include <unordered_map>

namespace gili {

// Decodes PNG/JPEG data URLs and Win32 HICONs via WIC into cached ID2D1Bitmaps,
// and draws all 14 Gili Icon Themes matching StyledAppIcons.tsx 1:1.
class IconCache {
public:
    bool initialize();
    void shutdown();

    ID2D1Bitmap* get_or_decode_icon(
        ID2D1DeviceContext* dc,
        const std::string& cache_key,
        const std::string& data_url,
        const std::string& fallback_exe_path,
        int64_t fallback_hwnd = 0
    );

    // Loads curated 3D macOS Sequoia .webp icons directly from public/icons/macos/<slug>.webp
    // so the macOS ("ios") icon theme works natively in Zero-WebView2 mode.
    ID2D1Bitmap* get_or_load_macos_curated_icon(
        ID2D1DeviceContext* dc,
        const std::string& app_id,
        const std::string& app_name,
        const std::string& target_path
    );

    void draw_themed_app_icon(
        ID2D1DeviceContext* dc,
        ID2D1Bitmap* bmp,
        const std::string& app_name,
        const RectF& tile_rect,
        const std::string& icon_theme,
        const ColorF& accent,
        bool is_light_surface,
        bool is_curated_icon = false
    );

private:
    winrt::com_ptr<IWICImagingFactory> wic_factory_;
    ID2D1Device* owner_device_ = nullptr;
    std::unordered_map<std::string, winrt::com_ptr<ID2D1Bitmap>> bitmaps_;
    std::unordered_map<std::string, uint64_t> failed_keys_ms_;
    std::unordered_map<std::string, size_t> data_url_hashes_;

    winrt::com_ptr<ID2D1Bitmap> decode_data_url(ID2D1DeviceContext* dc, const std::string& data_url);
    winrt::com_ptr<ID2D1Bitmap> extract_shell_icon(ID2D1DeviceContext* dc, const std::string& path);
    winrt::com_ptr<ID2D1Bitmap> extract_window_icon(ID2D1DeviceContext* dc, int64_t hwnd_val);
};

// Loads & caches official AI provider PNG logos (public/assets/ai/{claude,antigravity,openai}.png)
// and draws them into dst_rect. Inverts OpenAI's dark mark to white when dark_surface is true.
bool draw_ai_brand_logo(
    ID2D1DeviceContext* dc,
    const std::string& provider_id,
    const D2D1_RECT_F& dst_rect,
    bool dark_surface,
    float opacity = 1.0f
);
void clear_ai_brand_logo_cache();

} // namespace gili
