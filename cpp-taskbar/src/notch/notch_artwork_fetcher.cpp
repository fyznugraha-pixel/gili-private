#include "notch/notch_artwork_fetcher.h"
#include "notch/notch_lyrics_parsers.h"
#include "core/json_lite.h"

#include <Windows.h>
#include <winhttp.h>

#include <algorithm>
#include <cstdint>
#include <vector>

namespace gili {

namespace {

std::string url_encode_art(const std::string& s) {
    static constexpr char kHex[] = "0123456789ABCDEF";
    std::string out;
    out.reserve(s.size() * 2);
    for (unsigned char c : s) {
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
            c == '-' || c == '_' || c == '.' || c == '~') {
            out.push_back(static_cast<char>(c));
        } else if (c == ' ') {
            out += "%20";
        } else {
            out.push_back('%');
            out.push_back(kHex[c >> 4]);
            out.push_back(kHex[c & 15]);
        }
    }
    return out;
}

std::wstring utf8_to_wide_art_http(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return {};
    std::wstring out(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), out.data(), n);
    return out;
}

std::string base64_encode_bytes(const uint8_t* data, size_t len) {
    static constexpr char kB64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve(((len + 2) / 3) * 4);
    size_t i = 0;
    while (i + 2 < len) {
        uint32_t v = (static_cast<uint32_t>(data[i]) << 16) |
                     (static_cast<uint32_t>(data[i + 1]) << 8) |
                     static_cast<uint32_t>(data[i + 2]);
        out.push_back(kB64[(v >> 18) & 63]);
        out.push_back(kB64[(v >> 12) & 63]);
        out.push_back(kB64[(v >> 6) & 63]);
        out.push_back(kB64[v & 63]);
        i += 3;
    }
    if (i < len) {
        uint32_t v = static_cast<uint32_t>(data[i]) << 16;
        if (i + 1 < len) v |= static_cast<uint32_t>(data[i + 1]) << 8;
        out.push_back(kB64[(v >> 18) & 63]);
        out.push_back(kB64[(v >> 12) & 63]);
        out.push_back(i + 1 < len ? kB64[(v >> 6) & 63] : '=');
        out.push_back('=');
    }
    return out;
}

bool winhttp_download_url(
    const std::string& full_url,
    std::vector<uint8_t>& out,
    const std::atomic<bool>& stop_flag,
    size_t max_bytes = 3 * 1024 * 1024
) {
    out.clear();
    if (full_url.empty() || stop_flag.load(std::memory_order_acquire)) return false;

    std::wstring url_w = utf8_to_wide_art_http(full_url);
    URL_COMPONENTS uc{};
    uc.dwStructSize = sizeof(uc);
    wchar_t host_buf[256]{};
    wchar_t path_buf[2048]{};
    uc.lpszHostName = host_buf;
    uc.dwHostNameLength = 256;
    uc.lpszUrlPath = path_buf;
    uc.dwUrlPathLength = 2048;
    if (!WinHttpCrackUrl(url_w.c_str(), static_cast<DWORD>(url_w.size()), 0, &uc)) {
        return false;
    }

    HINTERNET hSession = WinHttpOpen(
        L"Mozilla/5.0 (Windows NT 10.0; Win64; x64) Gili/1.0",
        WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
        WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS,
        0
    );
    if (!hSession) return false;
    WinHttpSetTimeouts(hSession, 2500, 3000, 3000, 4500);

    bool ok = false;
    HINTERNET hConnect = WinHttpConnect(hSession, host_buf, uc.nPort, 0);
    if (hConnect) {
        DWORD flags = (uc.nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0;
        HINTERNET hReq = WinHttpOpenRequest(
            hConnect, L"GET", path_buf, nullptr,
            WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, flags
        );
        if (hReq) {
            if (WinHttpSendRequest(hReq, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
                WinHttpReceiveResponse(hReq, nullptr) &&
                !stop_flag.load(std::memory_order_acquire)) {
                DWORD status = 0;
                DWORD status_sz = sizeof(status);
                WinHttpQueryHeaders(
                    hReq, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                    WINHTTP_HEADER_NAME_BY_INDEX, &status, &status_sz, WINHTTP_NO_HEADER_INDEX
                );
                if (status >= 200 && status < 300) {
                    DWORD avail = 0;
                    while (!stop_flag.load(std::memory_order_acquire) &&
                           WinHttpQueryDataAvailable(hReq, &avail) && avail > 0) {
                        if (out.size() + avail > max_bytes) break;
                        size_t old_sz = out.size();
                        out.resize(old_sz + avail);
                        DWORD read = 0;
                        if (!WinHttpReadData(hReq, out.data() + old_sz, avail, &read)) {
                            out.resize(old_sz);
                            break;
                        }
                        out.resize(old_sz + read);
                    }
                    ok = !out.empty();
                }
            }
            WinHttpCloseHandle(hReq);
        }
        WinHttpCloseHandle(hConnect);
    }
    WinHttpCloseHandle(hSession);
    return ok;
}

std::string search_studio_artwork_url(const std::string& query, const std::atomic<bool>& stop_flag) {
    if (query.empty()) return {};

    // 1) iTunes Search API (600x600 JPEG)
    std::vector<uint8_t> body;
    std::string itunes_url = "https://itunes.apple.com/search?term=" + url_encode_art(query) + "&entity=song&limit=3";
    if (winhttp_download_url(itunes_url, body, stop_flag, 512 * 1024)) {
        std::string txt(reinterpret_cast<const char*>(body.data()), body.size());
        if (auto jv = parse_json(txt); jv && jv->is_object()) {
            if (const auto* results = jv->get("results"); results && results->is_array()) {
                for (const auto& item : results->as_array()) {
                    std::string art = item.get_string("artworkUrl100");
                    if (!art.empty()) {
                        size_t p = art.find("100x100bb");
                        if (p != std::string::npos) art.replace(p, 9, "600x600bb");
                        return art;
                    }
                }
            }
        }
    }

    if (stop_flag.load(std::memory_order_acquire)) return {};

    // 2) Deezer Search API (cover_big / cover_xl JPEG)
    std::string deezer_url = "https://api.deezer.com/search?q=" + url_encode_art(query) + "&limit=3";
    if (winhttp_download_url(deezer_url, body, stop_flag, 512 * 1024)) {
        std::string txt(reinterpret_cast<const char*>(body.data()), body.size());
        if (auto jv = parse_json(txt); jv && jv->is_object()) {
            if (const auto* data = jv->get("data"); data && data->is_array()) {
                for (const auto& item : data->as_array()) {
                    const auto* alb = item.get("album");
                    if (!alb || !alb->is_object()) continue;
                    std::string art = alb->get_string("cover_big");
                    if (art.empty()) art = alb->get_string("cover_xl");
                    if (art.empty()) art = alb->get_string("cover_medium");
                    if (!art.empty()) return art;
                }
            }
        }
    }
    return {};
}

} // namespace

std::string encode_wic_safe_image_data_url(const uint8_t* data, size_t len) {
    if (!data || len < 64) return {};
    // Only accept formats universally decoded by built-in Windows WIC (JPEG, PNG, BMP, GIF)
    std::string mime;
    if (len >= 3 && data[0] == 0xFF && data[1] == 0xD8 && data[2] == 0xFF) {
        mime = "image/jpeg";
    } else if (len >= 8 && data[0] == 0x89 && data[1] == 0x50 && data[2] == 0x4E && data[3] == 0x47) {
        mime = "image/png";
    } else if (len >= 2 && data[0] == 'B' && data[1] == 'M') {
        mime = "image/bmp";
    } else if (len >= 6 && data[0] == 'G' && data[1] == 'I' && data[2] == 'F') {
        mime = "image/gif";
    } else {
        return {};
    }
    return "data:" + mime + ";base64," + base64_encode_bytes(data, len);
}

std::string fetch_studio_artwork_data_url(
    const std::string& raw_title,
    const std::string& raw_artist,
    const std::atomic<bool>& stop_flag
) {
    std::string title = clean_lyrics_title(raw_title);
    if (title.empty()) title = raw_title;
    std::string artist = clean_lyrics_artist(raw_artist);
    if (title.empty()) return {};

    std::string query = artist.empty() ? title : (artist + " " + title);
    std::string img_url = search_studio_artwork_url(query, stop_flag);
    if (img_url.empty() && !artist.empty()) {
        img_url = search_studio_artwork_url(title, stop_flag);
    }
    if (img_url.empty() || stop_flag.load(std::memory_order_acquire)) return {};

    std::vector<uint8_t> img_bytes;
    if (!winhttp_download_url(img_url, img_bytes, stop_flag)) return {};
    return encode_wic_safe_image_data_url(img_bytes.data(), img_bytes.size());
}

} // namespace gili
