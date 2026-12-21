#include "notch/notch_app_logos.h"
#include "notch/notch_lucide_icons.h"

#include <Windows.h>
#include <commctrl.h>
#include <commoncontrols.h>
#include <d2d1svg.h>
#include <knownfolders.h>
#include <objbase.h>
#include <shellapi.h>
#include <shlobj.h>
#include <wincodec.h>
#include <winrt/base.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <vector>

namespace gili {
namespace {

std::string lower_ascii(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

bool ends_with_svg(const std::string& path) {
    return path.size() >= 4 && lower_ascii(path.substr(path.size() - 4)) == ".svg";
}

std::filesystem::path find_public_root() {
    static bool searched = false;
    static std::filesystem::path cached;
    if (searched) return cached;
    searched = true;

    wchar_t exe_buf[MAX_PATH]{};
    GetModuleFileNameW(nullptr, exe_buf, MAX_PATH);
    std::filesystem::path cur = std::filesystem::path(exe_buf).parent_path();

    for (int i = 0; i < 6 && !cur.empty(); ++i) {
        if (std::filesystem::exists(cur / "public" / "logo")) {
            cached = cur / "public";
            return cached;
        }
        if (std::filesystem::exists(cur / "logo")) {
            cached = cur;
            return cached;
        }
        auto parent = cur.parent_path();
        if (parent == cur) break;
        cur = parent;
    }

    std::error_code ec;
    auto cwd = std::filesystem::current_path(ec);
    if (!ec && std::filesystem::exists(cwd / "public" / "logo")) {
        cached = cwd / "public";
    }
    return cached;
}

struct LogoBmpCacheEntry {
    winrt::com_ptr<ID2D1Bitmap> bmp;
    bool attempted = false;
    bool step12_done = false;
};

struct LogoSvgCacheEntry {
    winrt::com_ptr<ID2D1SvgDocument> doc;
    bool attempted = false;
};

std::unordered_map<ID2D1Device*, std::unordered_map<std::string, LogoBmpCacheEntry>>& logo_bmp_cache() {
    static std::unordered_map<ID2D1Device*, std::unordered_map<std::string, LogoBmpCacheEntry>> cache;
    return cache;
}

std::unordered_map<ID2D1DeviceContext*, std::unordered_map<std::string, LogoSvgCacheEntry>>& logo_svg_cache() {
    static std::unordered_map<ID2D1DeviceContext*, std::unordered_map<std::string, LogoSvgCacheEntry>> cache;
    return cache;
}

std::unordered_map<ID2D1Device*, std::unordered_map<std::string, LogoBmpCacheEntry>>& logo_win_icon_cache() {
    static std::unordered_map<ID2D1Device*, std::unordered_map<std::string, LogoBmpCacheEntry>> cache;
    return cache;
}

ID2D1Device* d2d_device_key(ID2D1DeviceContext* dc) {
    if (!dc) return nullptr;
    winrt::com_ptr<ID2D1Device> dev;
    dc->GetDevice(dev.put());
    return dev.get();
}

std::wstring utf8_to_wide_logo(const std::string& s) {
    if (s.empty()) return {};
    int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    if (len <= 0) return {};
    std::wstring out(static_cast<size_t>(len), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), out.data(), len);
    return out;
}

std::string wide_to_utf8_logo(const wchar_t* ws) {
    if (!ws || !*ws) return {};
    int wlen = static_cast<int>(std::wcslen(ws));
    int len = WideCharToMultiByte(CP_UTF8, 0, ws, wlen, nullptr, 0, nullptr, nullptr);
    if (len <= 0) return {};
    std::string out(static_cast<size_t>(len), '\0');
    int written = WideCharToMultiByte(CP_UTF8, 0, ws, wlen, out.data(), len, nullptr, nullptr);
    if (written <= 0) return {};
    out.resize(static_cast<size_t>(written));
    return out;
}

struct AppsFolderIndex {
    std::unordered_map<std::string, std::string> by_aumid_lower;
    std::unordered_map<std::string, std::string> by_pfn_lower;
    std::unordered_map<std::string, std::string> by_name_lower;
    std::vector<std::pair<std::string, std::string>> names_and_aumids;
};

std::atomic<int> g_apps_folder_state{ 0 }; // 0 = idle, 1 = loading, 2 = ready
std::mutex g_apps_folder_mu;
AppsFolderIndex g_apps_folder_idx;

void trigger_apps_folder_index_async() {
    int expected = 0;
    if (!g_apps_folder_state.compare_exchange_strong(expected, 1, std::memory_order_acq_rel)) {
        return;
    }
    std::thread([]() {
        HRESULT hr_co = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        AppsFolderIndex built;
        winrt::com_ptr<IShellItem> folder;
        if (SUCCEEDED(SHGetKnownFolderItem(FOLDERID_AppsFolder, KF_FLAG_DEFAULT, nullptr, IID_PPV_ARGS(folder.put()))) && folder) {
            winrt::com_ptr<IEnumShellItems> enumerator;
            if (SUCCEEDED(folder->BindToHandler(nullptr, BHID_EnumItems, IID_PPV_ARGS(enumerator.put()))) && enumerator) {
                winrt::com_ptr<IShellItem> item;
                ULONG fetched = 0;
                while (enumerator->Next(1, item.put(), &fetched) == S_OK && fetched == 1 && item) {
                    PWSTR parsing = nullptr;
                    PWSTR display = nullptr;
                    std::string aumid;
                    std::string name;
                    if (SUCCEEDED(item->GetDisplayName(SIGDN_PARENTRELATIVEPARSING, &parsing)) && parsing) {
                        aumid = wide_to_utf8_logo(parsing);
                        CoTaskMemFree(parsing);
                    }
                    if (SUCCEEDED(item->GetDisplayName(SIGDN_NORMALDISPLAY, &display)) && display) {
                        name = wide_to_utf8_logo(display);
                        CoTaskMemFree(display);
                    }
                    if (!aumid.empty()) {
                        std::string low_a = lower_ascii(aumid);
                        built.by_aumid_lower.try_emplace(low_a, aumid);
                        size_t bang = low_a.find('!');
                        if (bang != std::string::npos && bang > 0) {
                            built.by_pfn_lower.try_emplace(low_a.substr(0, bang), aumid);
                        }
                        if (!name.empty()) {
                            std::string low_n = lower_ascii(name);
                            built.by_name_lower.try_emplace(low_n, aumid);
                            built.names_and_aumids.emplace_back(std::move(low_n), aumid);
                        }
                    }
                    item = nullptr;
                }
            }
        }
        {
            std::lock_guard<std::mutex> lk(g_apps_folder_mu);
            g_apps_folder_idx = std::move(built);
        }
        g_apps_folder_state.store(2, std::memory_order_release);
        folder = nullptr; // release the shell item while COM is still initialized on this thread
        if (SUCCEEDED(hr_co)) CoUninitialize();
    }).detach();
}

bool apps_folder_index_ready() {
    return g_apps_folder_state.load(std::memory_order_acquire) == 2;
}

std::string resolve_apps_folder_aumid(const std::string& app_name, const std::string& aumid) {
    if (!apps_folder_index_ready()) {
        trigger_apps_folder_index_async();
        return {};
    }
    std::lock_guard<std::mutex> lk(g_apps_folder_mu);
    const auto& idx = g_apps_folder_idx;
    std::string low_a = lower_ascii(aumid);
    if (!low_a.empty()) {
        if (auto it = idx.by_aumid_lower.find(low_a); it != idx.by_aumid_lower.end()) return it->second;
        size_t bang = low_a.find('!');
        std::string pfn = (bang != std::string::npos) ? low_a.substr(0, bang) : low_a;
        if (auto it = idx.by_pfn_lower.find(pfn); it != idx.by_pfn_lower.end()) return it->second;
    }
    std::string low_n = lower_ascii(app_name);
    while (!low_n.empty() && std::isspace(static_cast<unsigned char>(low_n.front()))) low_n.erase(low_n.begin());
    while (!low_n.empty() && std::isspace(static_cast<unsigned char>(low_n.back()))) low_n.pop_back();
    if (!low_n.empty()) {
        if (auto it = idx.by_name_lower.find(low_n); it != idx.by_name_lower.end()) return it->second;
        if (low_n.size() >= 4) {
            for (const auto& [cand_name, cand_aumid] : idx.names_and_aumids) {
                if (cand_name.rfind(low_n, 0) == 0 || low_n.rfind(cand_name, 0) == 0) {
                    return cand_aumid;
                }
            }
        }
    }
    return {};
}

winrt::com_ptr<ID2D1Bitmap> convert_wic_to_d2d_bitmap(ID2D1DeviceContext* dc, IWICImagingFactory* wic, IWICBitmapSource* src) {
    if (!dc || !wic || !src) return nullptr;
    winrt::com_ptr<IWICFormatConverter> conv;
    if (FAILED(wic->CreateFormatConverter(conv.put())) || !conv) return nullptr;
    if (FAILED(conv->Initialize(src, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0.0f, WICBitmapPaletteTypeCustom))) {
        return nullptr;
    }
    D2D1_BITMAP_PROPERTIES1 props = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_NONE,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)
    );
    winrt::com_ptr<ID2D1Bitmap1> bmp1;
    if (SUCCEEDED(dc->CreateBitmapFromWicBitmap(conv.get(), &props, bmp1.put())) && bmp1) {
        return bmp1;
    }
    return nullptr;
}

winrt::com_ptr<ID2D1Bitmap> extract_apps_folder_icon_bitmap(ID2D1DeviceContext* dc, IWICImagingFactory* wic, const std::string& aumid) {
    if (!dc || !wic || aumid.empty()) return nullptr;
    std::wstring parse = L"shell:AppsFolder\\" + utf8_to_wide_logo(aumid);
    winrt::com_ptr<IShellItemImageFactory> img_fac;
    if (FAILED(SHCreateItemFromParsingName(parse.c_str(), nullptr, IID_PPV_ARGS(img_fac.put()))) || !img_fac) {
        return nullptr;
    }
    HBITMAP hbmp = nullptr;
    SIZE sz{ 64, 64 };
    HRESULT hr = img_fac->GetImage(sz, SIIGBF_ICONONLY | SIIGBF_BIGGERSIZEOK, &hbmp);
    if (FAILED(hr) || !hbmp) {
        hr = img_fac->GetImage(sz, SIIGBF_RESIZETOFIT | SIIGBF_BIGGERSIZEOK, &hbmp);
    }
    if (FAILED(hr) || !hbmp) return nullptr;
    winrt::com_ptr<IWICBitmap> wic_bmp;
    HRESULT whr = wic->CreateBitmapFromHBITMAP(hbmp, nullptr, WICBitmapUseAlpha, wic_bmp.put());
    DeleteObject(hbmp);
    if (FAILED(whr) || !wic_bmp) return nullptr;
    return convert_wic_to_d2d_bitmap(dc, wic, wic_bmp.get());
}

std::wstring expand_known_folder_aumid_path(const std::string& aumid) {
    if (aumid.size() < 40 || aumid.front() != '{') return {};
    size_t close = aumid.find('}');
    if (close == std::string::npos || close + 1 >= aumid.size()) return {};
    std::wstring guid_w = utf8_to_wide_logo(aumid.substr(0, close + 1));
    KNOWNFOLDERID fid{};
    if (FAILED(CLSIDFromString(guid_w.c_str(), &fid))) return {};
    PWSTR base = nullptr;
    if (FAILED(SHGetKnownFolderPath(fid, 0, nullptr, &base)) || !base) return {};
    std::wstring full(base);
    CoTaskMemFree(base);
    std::wstring rel = utf8_to_wide_logo(aumid.substr(close + 1));
    if (!rel.empty() && rel.front() != L'\\' && !full.empty() && full.back() != L'\\') {
        full.push_back(L'\\');
    }
    full += rel;
    return full;
}

winrt::com_ptr<ID2D1Bitmap> extract_file_icon_bitmap(ID2D1DeviceContext* dc, IWICImagingFactory* wic, const std::wstring& file_path) {
    if (!dc || !wic || file_path.empty()) return nullptr;
    // Never probe UNC/network paths synchronously during D2D paint (can stall 5-30s on unreachable shares)
    if (file_path.size() >= 2 && file_path[0] == L'\\' && file_path[1] == L'\\') return nullptr;
    DWORD attrs = GetFileAttributesW(file_path.c_str());
    if (attrs == INVALID_FILE_ATTRIBUTES || (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0) return nullptr;

    HICON hicon = nullptr;
    SHFILEINFOW sfi{};
    if (SHGetFileInfoW(file_path.c_str(), 0, &sfi, sizeof(sfi), SHGFI_SYSICONINDEX)) {
        winrt::com_ptr<IImageList> img_list;
        if (SUCCEEDED(SHGetImageList(SHIL_EXTRALARGE, IID_PPV_ARGS(img_list.put()))) && img_list) {
            img_list->GetIcon(sfi.iIcon, ILD_TRANSPARENT, &hicon);
        }
    }
    if (!hicon) {
        if (!SHGetFileInfoW(file_path.c_str(), 0, &sfi, sizeof(sfi), SHGFI_ICON | SHGFI_LARGEICON) || !sfi.hIcon) {
            return nullptr;
        }
        hicon = sfi.hIcon;
    }
    winrt::com_ptr<IWICBitmap> wic_bmp;
    HRESULT hr = wic->CreateBitmapFromHICON(hicon, wic_bmp.put());
    DestroyIcon(hicon);
    if (FAILED(hr) || !wic_bmp) return nullptr;
    return convert_wic_to_d2d_bitmap(dc, wic, wic_bmp.get());
}

ID2D1Bitmap* load_cached_windows_app_icon(ID2D1DeviceContext* dc, const std::string& app_name, const std::string& aumid) {
    ID2D1Device* dev = d2d_device_key(dc);
    if (!dc || !dev || (app_name.empty() && aumid.empty())) return nullptr;
    std::string key = lower_ascii(aumid) + "|" + lower_ascii(app_name);
    auto& entry = logo_win_icon_cache()[dev][key];
    if (entry.attempted) {
        return entry.bmp.get();
    }
    entry.attempted = true;
    entry.bmp = nullptr;

    winrt::com_ptr<IWICImagingFactory> wic;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(wic.put()))) || !wic) {
        return nullptr;
    }

    // Steps 1-2 are deterministic; run them once so waiting for the AppsFolder index never re-probes the shell every frame
    if (!entry.step12_done) {
        entry.step12_done = true;
        // 1. Direct shell:AppsFolder\<AUMID> (ChatGPT MSIX, Store/UWP apps, registered Start Menu AUMIDs)
        if (!aumid.empty()) {
            entry.bmp = extract_apps_folder_icon_bitmap(dc, wic.get(), aumid);
            if (entry.bmp) return entry.bmp.get();

            // 2. KnownFolder GUID path (e.g. {1AC14E77-...}\WindowsPowerShell\v1.0\powershell.exe) or direct .exe path
            std::wstring expanded = expand_known_folder_aumid_path(aumid);
            if (!expanded.empty()) {
                entry.bmp = extract_file_icon_bitmap(dc, wic.get(), expanded);
                if (entry.bmp) return entry.bmp.get();
            }
            if (aumid.size() >= 3 && aumid[1] == ':') {
                entry.bmp = extract_file_icon_bitmap(dc, wic.get(), utf8_to_wide_logo(aumid));
                if (entry.bmp) return entry.bmp.get();
            }
        }
    }

    // 3. FOLDERID_AppsFolder index lookup by PFN / AUMID / friendly DisplayName
    if (!apps_folder_index_ready()) {
        trigger_apps_folder_index_async();
        // Allow retry once the background index finishes instead of permanently caching a miss
        entry.attempted = false;
        return nullptr;
    }
    std::string matched_aumid = resolve_apps_folder_aumid(app_name, aumid);
    if (!matched_aumid.empty() && lower_ascii(matched_aumid) != lower_ascii(aumid)) {
        entry.bmp = extract_apps_folder_icon_bitmap(dc, wic.get(), matched_aumid);
        if (entry.bmp) return entry.bmp.get();
    }
    return entry.bmp.get();
}

ID2D1Bitmap* load_cached_logo_bitmap(ID2D1DeviceContext* dc, const std::string& rel_path) {
    ID2D1Device* dev = d2d_device_key(dc);
    if (!dc || !dev || rel_path.empty()) return nullptr;
    auto& bucket = logo_bmp_cache()[dev];

    auto& entry = bucket[rel_path];
    if (entry.attempted) {
        return entry.bmp.get();
    }
    entry.attempted = true;
    entry.bmp = nullptr;

    std::filesystem::path root = find_public_root();
    if (root.empty()) return nullptr;
    std::filesystem::path full = root / rel_path;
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

    winrt::com_ptr<IWICFormatConverter> conv;
    if (FAILED(wic->CreateFormatConverter(conv.put())) || !conv) return nullptr;
    if (FAILED(conv->Initialize(frame.get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0.0f, WICBitmapPaletteTypeCustom))) {
        return nullptr;
    }

    D2D1_BITMAP_PROPERTIES1 props = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_NONE,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)
    );
    winrt::com_ptr<ID2D1Bitmap1> bmp1;
    if (SUCCEEDED(dc->CreateBitmapFromWicBitmap(conv.get(), &props, bmp1.put())) && bmp1) {
        entry.bmp = bmp1;
    }
    return entry.bmp.get();
}

ID2D1SvgDocument* load_cached_svg_doc(ID2D1DeviceContext5* dc5, const std::string& rel_path) {
    if (!dc5 || rel_path.empty()) return nullptr;
    auto& all_svg = logo_svg_cache();
    if (all_svg.size() > 8 && all_svg.find(static_cast<ID2D1DeviceContext*>(dc5)) == all_svg.end()) {
        all_svg.clear();
    }
    auto& bucket = all_svg[static_cast<ID2D1DeviceContext*>(dc5)];

    auto& entry = bucket[rel_path];
    if (entry.attempted) {
        return entry.doc.get();
    }
    entry.attempted = true;
    entry.doc = nullptr;

    std::filesystem::path root = find_public_root();
    if (root.empty()) return nullptr;
    std::filesystem::path full = root / rel_path;
    std::ifstream ifs(full, std::ios::binary | std::ios::ate);
    if (!ifs) return nullptr;
    std::streamsize sz = ifs.tellg();
    if (sz <= 0 || sz > 256 * 1024) return nullptr;
    ifs.seekg(0, std::ios::beg);

    HGLOBAL hmem = GlobalAlloc(GMEM_MOVEABLE, static_cast<SIZE_T>(sz));
    if (!hmem) return nullptr;
    void* ptr = GlobalLock(hmem);
    if (!ptr) { GlobalFree(hmem); return nullptr; }
    ifs.read(static_cast<char*>(ptr), sz);
    GlobalUnlock(hmem);

    winrt::com_ptr<IStream> stream;
    if (FAILED(CreateStreamOnHGlobal(hmem, TRUE, stream.put())) || !stream) {
        GlobalFree(hmem);
        return nullptr;
    }

    winrt::com_ptr<ID2D1SvgDocument> doc;
    if (SUCCEEDED(dc5->CreateSvgDocument(stream.get(), D2D1::SizeF(24.0f, 24.0f), doc.put())) && doc) {
        entry.doc = doc;
    }
    return entry.doc.get();
}

struct ResolvedLogo {
    std::string rel_path;
    D2D1_COLOR_F brand_color{ 0.22f, 0.51f, 0.96f, 1.0f };
    LucideIcon fallback_icon = LucideIcon::Bell;
};

ResolvedLogo resolve_logo(const std::string& app_name, const std::string& cat_hint) {
    std::string h = lower_ascii(app_name + " " + cat_hint);
    if (h.find("whatsapp") != std::string::npos) return { "logo/whatsapp.svg", D2D1::ColorF(0.145f, 0.827f, 0.400f, 1.0f), LucideIcon::Bell };
    if (h.find("telegram") != std::string::npos) return { "logo/telegram.svg", D2D1::ColorF(0.133f, 0.620f, 0.851f, 1.0f), LucideIcon::Bell };
    if (h.find("discord") != std::string::npos)  return { "logo/discord.webp", D2D1::ColorF(0.345f, 0.396f, 0.949f, 1.0f), LucideIcon::Bell };
    if (h.find("spotify") != std::string::npos)  return { "logo/spotify.png", D2D1::ColorF(0.114f, 0.725f, 0.329f, 1.0f), LucideIcon::Music2 };
    if (h.find("youtube music") != std::string::npos) return { "logo/youtube-music.png", D2D1::ColorF(1.0f, 0.0f, 0.0f, 1.0f), LucideIcon::Music2 };
    if (h.find("youtube") != std::string::npos)  return { "logo/youtube.png", D2D1::ColorF(1.0f, 0.0f, 0.0f, 1.0f), LucideIcon::Play };
    if (h.find("apple") != std::string::npos)    return { "logo/apple-music.png", D2D1::ColorF(0.980f, 0.141f, 0.235f, 1.0f), LucideIcon::Music2 };
    if (h.find("itunes") != std::string::npos)   return { "logo/itunes.png", D2D1::ColorF(0.980f, 0.141f, 0.235f, 1.0f), LucideIcon::Music2 };
    if (h.find("tidal") != std::string::npos)    return { "logo/tidal.png", D2D1::ColorF(0.85f, 0.88f, 0.94f, 1.0f), LucideIcon::Music2 };
    if (h.find("deezer") != std::string::npos)   return { "logo/deezer.png", D2D1::ColorF(0.64f, 0.22f, 1.0f, 1.0f), LucideIcon::Music2 };
    if (h.find("soundcloud") != std::string::npos) return { "logo/soundcloud.png", D2D1::ColorF(1.0f, 0.33f, 0.0f, 1.0f), LucideIcon::Music2 };
    if (h.find("amazon") != std::string::npos)   return { "logo/amazon-music.png", D2D1::ColorF(0.15f, 0.82f, 0.85f, 1.0f), LucideIcon::Music2 };
    if (h.find("qobuz") != std::string::npos)    return { "logo/qobuz.png", D2D1::ColorF(0.18f, 0.56f, 0.96f, 1.0f), LucideIcon::Music2 };
    if (h.find("bandcamp") != std::string::npos) return { "logo/bandcamp.png", D2D1::ColorF(0.25f, 0.62f, 0.72f, 1.0f), LucideIcon::Music2 };
    if (h.find("cider") != std::string::npos)    return { "logo/cider.png", D2D1::ColorF(0.98f, 0.14f, 0.24f, 1.0f), LucideIcon::Music2 };
    if (h.find("spotube") != std::string::npos)  return { "logo/spotube.png", D2D1::ColorF(0.11f, 0.73f, 0.33f, 1.0f), LucideIcon::Music2 };
    if (h.find("foobar") != std::string::npos)   return { "logo/foobar2000.png", D2D1::ColorF(0.75f, 0.77f, 0.82f, 1.0f), LucideIcon::Music2 };
    if (h.find("musicbee") != std::string::npos) return { "logo/musicbee.png", D2D1::ColorF(0.98f, 0.72f, 0.14f, 1.0f), LucideIcon::Music2 };
    if (h.find("aimp") != std::string::npos)     return { "logo/aimp.png", D2D1::ColorF(0.98f, 0.56f, 0.14f, 1.0f), LucideIcon::Music2 };
    if (h.find("winamp") != std::string::npos)   return { "logo/winamp.png", D2D1::ColorF(0.98f, 0.75f, 0.14f, 1.0f), LucideIcon::Music2 };
    if (h.find("dopamine") != std::string::npos) return { "logo/dopamine.png", D2D1::ColorF(0.22f, 0.65f, 0.98f, 1.0f), LucideIcon::Music2 };
    if (h.find("plex") != std::string::npos)     return { "logo/plex.png", D2D1::ColorF(0.90f, 0.63f, 0.05f, 1.0f), LucideIcon::Music2 };
    if (h.find("jellyfin") != std::string::npos) return { "logo/jellyfin.png", D2D1::ColorF(0.56f, 0.36f, 0.96f, 1.0f), LucideIcon::Music2 };
    if (h.find("potplayer") != std::string::npos) return { "logo/potplayer.png", D2D1::ColorF(0.98f, 0.78f, 0.12f, 1.0f), LucideIcon::Film };
    if (h.find("bitchord") != std::string::npos) return { "logo/bitchord.png", D2D1::ColorF(0.35f, 0.60f, 0.98f, 1.0f), LucideIcon::Music2 };
    if (h.find("moosync") != std::string::npos)  return { "logo/moosync.png", D2D1::ColorF(0.40f, 0.80f, 0.65f, 1.0f), LucideIcon::Music2 };
    if (h.find("feishin") != std::string::npos)  return { "logo/feishin.png", D2D1::ColorF(0.22f, 0.51f, 0.96f, 1.0f), LucideIcon::Music2 };
    if (h.find("media player") != std::string::npos) return { "logo/windows-media-player.png", D2D1::ColorF(0.22f, 0.51f, 0.96f, 1.0f), LucideIcon::Music2 };
    if (h.find("chrome") != std::string::npos)   return { "logo/chrome.png", D2D1::ColorF(0.259f, 0.522f, 0.957f, 1.0f), LucideIcon::Bell };
    if (h.find("edge") != std::string::npos)     return { "logo/edge.png", D2D1::ColorF(0.0f, 0.471f, 0.843f, 1.0f), LucideIcon::Bell };
    if (h.find("firefox") != std::string::npos)  return { "logo/firefox.png", D2D1::ColorF(1.0f, 0.443f, 0.224f, 1.0f), LucideIcon::Bell };
    if (h.find("brave") != std::string::npos)    return { "logo/brave.png", D2D1::ColorF(0.984f, 0.329f, 0.169f, 1.0f), LucideIcon::Bell };
    if (h.find("vlc") != std::string::npos)      return { "logo/vlc.png", D2D1::ColorF(1.0f, 0.533f, 0.0f, 1.0f), LucideIcon::Film };
    if (h.find("instagram") != std::string::npos) return { "logo/Instagram_icon.png", D2D1::ColorF(0.882f, 0.188f, 0.424f, 1.0f), LucideIcon::Bell };
    if (h.find("reminder") != std::string::npos || h.find("pengingat") != std::string::npos || h.find("todo") != std::string::npos) {
        return { "", D2D1::ColorF(0.961f, 0.620f, 0.043f, 1.0f), LucideIcon::Bell };
    }
    if (h.find("system sound") != std::string::npos) {
        return { "", D2D1::ColorF(0.84f, 0.84f, 0.88f, 1.0f), LucideIcon::Volume2 };
    }
    std::string app_low = lower_ascii(app_name);
    if (app_low == "system" || app_low == "sistem" || h.find("gili") != std::string::npos) {
        return { "gili-icons/app-icon/png/gili-app-icon-64.png", D2D1::ColorF(0.220f, 0.510f, 0.965f, 1.0f), LucideIcon::Bell };
    }
    return { "", D2D1::ColorF(0.220f, 0.510f, 0.965f, 1.0f), LucideIcon::Bell };
}

} // namespace

void draw_notch_app_logo_box(
    ID2D1DeviceContext* dc,
    const D2D1_RECT_F& box_rect,
    float corner_radius,
    const std::string& app_name,
    const std::string& category_hint,
    bool muted,
    float alpha,
    bool use_tinted_notif_box,
    const std::string& aumid
) {
    if (!dc || alpha <= 0.02f) return;
    ResolvedLogo info = resolve_logo(app_name, category_hint);
    float eff_a = muted ? (alpha * 0.42f) : alpha;

    // For apps without a bundled brand asset, resolve their authentic Windows icon before painting the plate
    std::string h_low = lower_ascii(app_name + " " + category_hint);
    bool is_internal_glyph = (h_low.find("reminder") != std::string::npos ||
                              h_low.find("pengingat") != std::string::npos ||
                              h_low.find("todo") != std::string::npos ||
                              h_low.find("system sound") != std::string::npos);
    ID2D1Bitmap* win_icon_bmp = (info.rel_path.empty() && !is_internal_glyph)
        ? load_cached_windows_app_icon(dc, app_name, aumid)
        : nullptr;

    D2D1_COLOR_F bg_col = win_icon_bmp
        ? D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.09f * eff_a)
        : (use_tinted_notif_box
            ? D2D1::ColorF(info.brand_color.r, info.brand_color.g, info.brand_color.b, 0.16f * eff_a)
            : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.09f * eff_a));
    winrt::com_ptr<ID2D1SolidColorBrush> bg_br, brd_br;
    dc->CreateSolidColorBrush(bg_col, bg_br.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.10f * eff_a), brd_br.put());
    if (bg_br) dc->FillRoundedRectangle(D2D1::RoundedRect(box_rect, corner_radius, corner_radius), bg_br.get());
    if ((!use_tinted_notif_box || win_icon_bmp) && brd_br) {
        dc->DrawRoundedRectangle(D2D1::RoundedRect(box_rect, corner_radius, corner_radius), brd_br.get(), 1.0f);
    }

    float bw = box_rect.right - box_rect.left;
    float bh = box_rect.bottom - box_rect.top;
    float cx = (box_rect.left + box_rect.right) * 0.5f;
    float cy = (box_rect.top + box_rect.bottom) * 0.5f;
    float icon_sz = std::min(bw, bh) * 0.62f;

    if (win_icon_bmp) {
        float win_sz = std::min(bw, bh) * 0.76f;
        D2D1_RECT_F dst = D2D1::RectF(cx - win_sz * 0.5f, cy - win_sz * 0.5f, cx + win_sz * 0.5f, cy + win_sz * 0.5f);
        dc->DrawBitmap(win_icon_bmp, &dst, eff_a, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, nullptr);
        return;
    }

    // 1. Native Direct2D SVG renderer for exact .svg files in public/logo/ (WhatsApp, Telegram, etc.)
    if (!info.rel_path.empty() && ends_with_svg(info.rel_path)) {
        winrt::com_ptr<ID2D1DeviceContext5> dc5;
        if (SUCCEEDED(dc->QueryInterface(IID_PPV_ARGS(dc5.put()))) && dc5) {
            ID2D1SvgDocument* svg = load_cached_svg_doc(dc5.get(), info.rel_path);
            if (svg) {
                D2D1_MATRIX_3X2_F prev{};
                dc->GetTransform(&prev);
                float scale = icon_sz / 24.0f;
                D2D1_MATRIX_3X2_F xform =
                    D2D1::Matrix3x2F::Scale(scale, scale) *
                    D2D1::Matrix3x2F::Translation(cx - icon_sz * 0.5f, cy - icon_sz * 0.5f) *
                    prev;
                dc->SetTransform(xform);
                if (eff_a < 0.99f) {
                    dc->PushLayer(D2D1::LayerParameters(D2D1::InfiniteRect(), nullptr, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE, D2D1::IdentityMatrix(), eff_a), nullptr);
                    dc5->DrawSvgDocument(svg);
                    dc->PopLayer();
                } else {
                    dc5->DrawSvgDocument(svg);
                }
                dc->SetTransform(prev);
                return;
            }
        }
    }

    // 2. WIC bitmap loader for exact .png / .webp files in public/logo/ & public/gili-icons/
    if (!info.rel_path.empty() && !ends_with_svg(info.rel_path)) {
        ID2D1Bitmap* bmp = load_cached_logo_bitmap(dc, info.rel_path);
        if (bmp) {
            D2D1_RECT_F dst = D2D1::RectF(cx - icon_sz * 0.5f, cy - icon_sz * 0.5f, cx + icon_sz * 0.5f, cy + icon_sz * 0.5f);
            dc->DrawBitmap(bmp, &dst, eff_a, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, nullptr);
            return;
        }
    }

    // 3. Lucide icon fallback (Reminders -> Bell, System Sounds -> Volume2)
    D2D1_COLOR_F ic_col = info.brand_color;
    ic_col.a = eff_a;
    draw_lucide_icon(dc, info.fallback_icon, cx, cy, icon_sz * 0.90f, ic_col, 2.1f);
}

void notch_clear_app_logo_cache() {
    logo_bmp_cache().clear();
    logo_svg_cache().clear();
    logo_win_icon_cache().clear();
}

void notch_clear_app_logo_cache_for_dc(ID2D1DeviceContext* dc) {
    if (!dc) return;
    logo_svg_cache().erase(dc);
}

} // namespace gili
