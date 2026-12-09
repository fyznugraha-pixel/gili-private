#pragma once

#include <atomic>
#include <string>

namespace gili {

// 1:1 port of src/services/artworkService.ts:
// Fetches high-res JPEG/PNG album artwork via iTunes Search API (600x600bb) with Deezer fallback,
// returning a WIC-safe `data:image/...;base64,...` URL (or empty string if not found).
std::string fetch_studio_artwork_data_url(
    const std::string& raw_title,
    const std::string& raw_artist,
    const std::atomic<bool>& stop_flag
);

// Encodes raw image bytes into a `data:image/...;base64,...` data URL if valid JPEG/PNG/BMP/GIF.
// Returns empty string if empty or unsupported by Windows WIC.
std::string encode_wic_safe_image_data_url(const uint8_t* data, size_t len);

} // namespace gili
