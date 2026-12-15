#include "win32/standalone_apps.h"

#include <Windows.h>
#include <dwmapi.h>
#include <endpointvolume.h>
#include <mmdeviceapi.h>
#include <objbase.h>
#include <propkey.h>
#include <propsys.h>
#include <psapi.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <winrt/base.h>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <unordered_map>
#include <unordered_set>

namespace gili {

namespace {

std::string wide_to_utf8(const std::wstring& ws) {
    if (ws.empty()) return {};
    int needed = WideCharToMultiByte(CP_UTF8, 0, ws.c_str(), static_cast<int>(ws.size()), nullptr, 0, nullptr, nullptr);
    if (needed <= 0) return {};
    std::string out(static_cast<size_t>(needed), '\0');
    WideCharToMultiByte(CP_UTF8, 0, ws.c_str(), static_cast<int>(ws.size()), out.data(), needed, nullptr, nullptr);
    return out;
}

std::wstring utf8_to_wide(const std::string& s) {
    if (s.empty()) return {};
    int needed = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    if (needed <= 0) return {};
    std::wstring out(static_cast<size_t>(needed), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), out.data(), needed);
    return out;
}

std::string to_lower_ascii(std::string s) {
    for (char& c : s) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

std::string query_window_aumid(HWND hwnd, std::string* out_display_name = nullptr) {
    winrt::com_ptr<IPropertyStore> store;
    if (FAILED(SHGetPropertyStoreForWindow(hwnd, IID_PPV_ARGS(store.put()))) || !store) {
        return {};
    }
    auto read_prop = [&](const PROPERTYKEY& pk) -> std::string {
        PROPVARIANT pv{};
        PropVariantInit(&pv);
        std::string res;
        if (SUCCEEDED(store->GetValue(pk, &pv))) {
            if (pv.vt == VT_LPWSTR && pv.pwszVal) {
                res = wide_to_utf8(pv.pwszVal);
            } else if (pv.vt == VT_BSTR && pv.bstrVal) {
                res = wide_to_utf8(pv.bstrVal);
            }
            PropVariantClear(&pv);
        }
        return res;
    };
    if (out_display_name) {
        std::string dn = read_prop(PKEY_AppUserModel_RelaunchDisplayNameResource);
        if (!dn.empty() && dn[0] != '@') {
            *out_display_name = std::move(dn);
        }
    }
    return read_prop(PKEY_AppUserModel_ID);
}

std::string extract_standalone_pwa_key(const std::string& exe_low, const std::string& aumid, const std::string& args) {
    std::string aumid_low = to_lower_ascii(aumid);
    size_t crx_pos = aumid_low.find("_crx_");
    if (crx_pos != std::string::npos) {
        std::string tail = aumid_low.substr(crx_pos + 5);
        size_t end = tail.find_first_of(". !\t\"");
        std::string id = (end == std::string::npos) ? tail : tail.substr(0, end);
        if (!id.empty()) return "crx:" + id;
    }
    std::string args_low = to_lower_ascii(args);
    size_t app_id_pos = args_low.find("--app-id=");
    if (app_id_pos != std::string::npos) {
        std::string tail = args_low.substr(app_id_pos + 9);
        if (!tail.empty() && tail[0] == '"') tail.erase(0, 1);
        size_t end = tail.find_first_of(" \"\t");
        std::string id = (end == std::string::npos) ? tail : tail.substr(0, end);
        if (!id.empty()) return "crx:" + id;
    }
    const bool is_browser = (exe_low == "msedge.exe" || exe_low == "msedge_proxy.exe"
        || exe_low == "chrome.exe" || exe_low == "chrome_proxy.exe"
        || exe_low == "brave.exe" || exe_low == "vivaldi.exe" || exe_low == "opera.exe");
    if (is_browser && !aumid_low.empty()
        && aumid_low != "msedge" && aumid_low.rfind("msedge.userdata.", 0) != 0
        && aumid_low != "chrome" && aumid_low.rfind("chrome.userdata.", 0) != 0
        && aumid_low != "brave" && aumid_low.rfind("brave.userdata.", 0) != 0) {
        return "aumid:" + aumid_low;
    }
    return {};
}

std::string extract_filename(const std::string& path) {
    size_t p = path.find_last_of("\\/");
    return (p == std::string::npos) ? path : path.substr(p + 1);
}

bool resolve_shortcut(const std::wstring& lnk_path, std::string& out_target, std::string& out_args) {
    winrt::com_ptr<IShellLinkW> sl;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(sl.put()))) || !sl) {
        return false;
    }
    winrt::com_ptr<IPersistFile> pf;
    if (FAILED(sl->QueryInterface(IID_PPV_ARGS(pf.put()))) || !pf) return false;
    if (FAILED(pf->Load(lnk_path.c_str(), STGM_READ))) return false;

    wchar_t target[MAX_PATH]{};
    wchar_t args[512]{};
    WIN32_FIND_DATAW fd{};
    sl->GetPath(target, MAX_PATH, &fd, SLGP_RAWPATH);
    sl->GetArguments(args, 512);
    out_target = wide_to_utf8(target);
    out_args = wide_to_utf8(args);
    return !out_target.empty();
}

bool is_taskbar_window(HWND hwnd) {
    if (!IsWindowVisible(hwnd)) return false;
    LONG_PTR ex = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    if ((ex & WS_EX_TOOLWINDOW) != 0) return false;
    if ((ex & WS_EX_NOACTIVATE) != 0 && (ex & WS_EX_APPWINDOW) == 0) return false;
    if (GetWindow(hwnd, GW_OWNER) != nullptr && (ex & WS_EX_APPWINDOW) == 0) return false;

    int cloaked = 0;
    if (SUCCEEDED(DwmGetWindowAttribute(hwnd, DWMWA_CLOAKED, &cloaked, sizeof(cloaked))) && cloaked != 0) {
        return false;
    }

    if ((ex & WS_EX_LAYERED) != 0) {
        BYTE alpha = 255;
        DWORD flags = 0;
        if (GetLayeredWindowAttributes(hwnd, nullptr, &alpha, &flags) && (flags & LWA_ALPHA) != 0 && alpha == 0) {
            return false;
        }
    }

    int len = GetWindowTextLengthW(hwnd);
    if (len <= 0) return false;
    return true;
}

std::string query_process_path(DWORD pid);

// Resolves the real UWP/Store app executable hosted inside ApplicationFrameHost.exe (WhatsApp, Settings, Netflix, etc.)
bool resolve_uwp_child_process(HWND frame_hwnd, DWORD frame_pid, std::string& out_exe_path) {
    static std::unordered_map<int64_t, std::string> uwp_cache;
    int64_t key = reinterpret_cast<int64_t>(frame_hwnd);

    HWND core = FindWindowExW(frame_hwnd, nullptr, L"Windows.UI.Core.CoreWindow", nullptr);
    if (core) {
        DWORD child_pid = 0;
        GetWindowThreadProcessId(core, &child_pid);
        if (child_pid != 0 && child_pid != frame_pid) {
            std::string p = query_process_path(child_pid);
            if (!p.empty()) {
                uwp_cache[key] = p;
                out_exe_path = std::move(p);
                return true;
            }
        }
    }

    // Also scan any child window with a different PID (WinUI 3 / DesktopWindowXamlSource apps like WhatsApp)
    struct ChildCtx { DWORD frame_pid; DWORD found_pid; };
    ChildCtx cctx{ frame_pid, 0 };
    EnumChildWindows(frame_hwnd, [](HWND ch, LPARAM lp) -> BOOL {
        auto* cc = reinterpret_cast<ChildCtx*>(lp);
        DWORD pid = 0;
        GetWindowThreadProcessId(ch, &pid);
        if (pid != 0 && pid != cc->frame_pid) {
            cc->found_pid = pid;
            return FALSE;
        }
        return TRUE;
    }, reinterpret_cast<LPARAM>(&cctx));

    if (cctx.found_pid != 0) {
        std::string p = query_process_path(cctx.found_pid);
        if (!p.empty()) {
            uwp_cache[key] = p;
            out_exe_path = std::move(p);
            return true;
        }
    }

    auto it = uwp_cache.find(key);
    if (it != uwp_cache.end()) {
        out_exe_path = it->second;
        return true;
    }
    return false;
}

std::string query_process_path(DWORD pid) {
    HANDLE proc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!proc) return {};
    wchar_t buf[MAX_PATH]{};
    DWORD sz = MAX_PATH;
    std::string out;
    if (QueryFullProcessImageNameW(proc, 0, buf, &sz)) {
        out = wide_to_utf8(std::wstring(buf, sz));
    }
    CloseHandle(proc);
    return out;
}

struct AppsFolderEntry {
    std::string aumid;
    std::string display_name;
};

// Enumerates shell:AppsFolder once to resolve bare UWP PackageFamilyNames (e.g. Netflix) & friendly display names
const std::unordered_map<std::string, AppsFolderEntry>& get_apps_folder_index() {
    static bool loaded = false;
    static std::unordered_map<std::string, AppsFolderEntry> index;
    if (loaded) return index;
    loaded = true;

    winrt::com_ptr<IShellItem> folder;
    if (FAILED(SHGetKnownFolderItem(FOLDERID_AppsFolder, KF_FLAG_DEFAULT, nullptr, IID_PPV_ARGS(folder.put()))) || !folder) {
        return index;
    }
    winrt::com_ptr<IEnumShellItems> enumerator;
    if (FAILED(folder->BindToHandler(nullptr, BHID_EnumItems, IID_PPV_ARGS(enumerator.put()))) || !enumerator) {
        return index;
    }

    winrt::com_ptr<IShellItem> item;
    ULONG fetched = 0;
    while (enumerator->Next(1, item.put(), &fetched) == S_OK && fetched == 1 && item) {
        PWSTR parsing = nullptr;
        PWSTR display = nullptr;
        std::string aumid;
        std::string name;
        if (SUCCEEDED(item->GetDisplayName(SIGDN_PARENTRELATIVEPARSING, &parsing)) && parsing) {
            aumid = wide_to_utf8(parsing);
            CoTaskMemFree(parsing);
        }
        if (SUCCEEDED(item->GetDisplayName(SIGDN_NORMALDISPLAY, &display)) && display) {
            name = wide_to_utf8(display);
            CoTaskMemFree(display);
        }
        if (!aumid.empty()) {
            std::string low = to_lower_ascii(aumid);
            AppsFolderEntry e{ aumid, name.empty() ? aumid : name };
            index[low] = e;
            size_t bang = low.find('!');
            if (bang != std::string::npos) {
                std::string pfn = low.substr(0, bang);
                if (index.find(pfn) == index.end()) {
                    index[pfn] = e;
                }
            }
        }
        item = nullptr;
    }
    return index;
}

struct TaskbandPinToken {
    bool is_uwp = false;
    std::string value; // .lnk filename OR UWP AUMID/PFN
};

bool looks_like_pfn_hash(const std::string& suffix) {
    if (suffix.size() != 13) return false;
    for (unsigned char c : suffix) {
        if (!std::isalnum(c)) return false;
    }
    return true;
}

std::vector<TaskbandPinToken> parse_taskband_favorites_registry() {
    std::vector<TaskbandPinToken> out;
    HKEY hkey = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Taskband", 0, KEY_READ, &hkey) != ERROR_SUCCESS) {
        return out;
    }
    DWORD type = 0;
    DWORD byte_len = 0;
    if (RegQueryValueExW(hkey, L"Favorites", nullptr, &type, nullptr, &byte_len) != ERROR_SUCCESS || byte_len < 4) {
        RegCloseKey(hkey);
        return out;
    }
    std::vector<uint8_t> raw(byte_len);
    if (RegQueryValueExW(hkey, L"Favorites", nullptr, &type, raw.data(), &byte_len) != ERROR_SUCCESS) {
        RegCloseKey(hkey);
        return out;
    }
    RegCloseKey(hkey);

    // Scan UTF-16LE printable ASCII/Unicode runs in exact binary order
    std::unordered_set<std::string> seen;
    const size_t wcount = byte_len / 2;
    const wchar_t* wbuf = reinterpret_cast<const wchar_t*>(raw.data());
    std::wstring run;
    auto flush_run = [&]() {
        if (run.size() < 5) {
            run.clear();
            return;
        }
        std::string s = wide_to_utf8(run);
        run.clear();
        while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.erase(s.begin());
        while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.pop_back();
        if (s.size() < 5) return;

        std::string low = to_lower_ascii(s);
        // 1. .lnk filename (e.g. "File Explorer.lnk" or full path ending in .lnk)
        if (low.size() > 4 && low.compare(low.size() - 4, 4, ".lnk") == 0) {
            std::string fname = extract_filename(s);
            std::string fkey = "lnk:" + to_lower_ascii(fname);
            if (!fname.empty() && fname[0] != '.' && fname.find('~') == std::string::npos && seen.insert(fkey).second) {
                out.push_back({ false, fname });
            }
            return;
        }
        // 2. UWP AUMID ("Pkg_13charHash!AppId")
        size_t bang = s.find('!');
        size_t under = s.find('_');
        if (bang != std::string::npos && under != std::string::npos && under < bang && s.find('\\') == std::string::npos && s.find(' ') == std::string::npos) {
            std::string pfn = s.substr(0, bang);
            std::string hash = pfn.substr(under + 1);
            if (looks_like_pfn_hash(hash)) {
                std::string pkey = "uwp:" + to_lower_ascii(pfn);
                if (seen.insert(pkey).second) {
                    out.push_back({ true, s });
                }
            }
            return;
        }
        // 3. Bare UWP PackageFamilyName ("4DF9E0F8.Netflix_mcm4njqhnhss8")
        if (under != std::string::npos && s.find('\\') == std::string::npos && s.find(' ') == std::string::npos && s.find('.') != std::string::npos) {
            std::string hash = s.substr(under + 1);
            if (looks_like_pfn_hash(hash)) {
                std::string pkey = "uwp:" + low;
                if (seen.insert(pkey).second) {
                    out.push_back({ true, s });
                }
            }
        }
    };

    for (size_t i = 0; i < wcount; ++i) {
        wchar_t ch = wbuf[i];
        if (ch >= 0x20 && ch < 0x7F) {
            run.push_back(ch);
        } else {
            flush_run();
        }
    }
    flush_run();
    return out;
}

std::string friendly_name_from_aumid(const std::string& aumid) {
    std::string base = aumid;
    size_t bang = base.find('!');
    if (bang != std::string::npos) base = base.substr(0, bang);
    size_t under = base.find('_');
    if (under != std::string::npos) base = base.substr(0, under);
    size_t dot = base.rfind('.');
    if (dot != std::string::npos && dot + 1 < base.size()) base = base.substr(dot + 1);
    return base.empty() ? aumid : base;
}

} // namespace

std::vector<DockAppItem> enumerate_standalone_dock_apps() {
    // Cache pinned .lnk shortcuts once so periodic refresh never blocks the UI thread on disk/COM I/O
    static bool pinned_loaded = false;
    static std::vector<DockAppItem> cached_pinned;
    static std::vector<std::string> cached_pinned_keys;

    if (!pinned_loaded) {
        pinned_loaded = true;
        std::filesystem::path pin_dir;
        PWSTR roaming = nullptr;
        if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &roaming)) && roaming) {
            pin_dir = std::filesystem::path(roaming)
                / L"Microsoft" / L"Internet Explorer" / L"Quick Launch" / L"User Pinned" / L"TaskBar";
            CoTaskMemFree(roaming);
        }

        std::unordered_set<std::string> added_lnk_lower;
        std::unordered_set<std::string> added_id_lower;

        auto add_lnk_file = [&](const std::filesystem::path& lnk_file) {
            std::error_code ec;
            if (!std::filesystem::exists(lnk_file, ec) || !std::filesystem::is_regular_file(lnk_file, ec)) return;
            std::string fname_low = to_lower_ascii(wide_to_utf8(lnk_file.filename().wstring()));
            if (!added_lnk_lower.insert(fname_low).second) return;

            DockAppItem item{};
            item.lnk_path = wide_to_utf8(lnk_file.wstring());
            item.name = wide_to_utf8(lnk_file.stem().wstring());
            resolve_shortcut(lnk_file.wstring(), item.target_path, item.arguments);
            item.exe_name = extract_filename(item.target_path);
            std::string exe_low = to_lower_ascii(item.exe_name);
            std::string pwa_key = extract_standalone_pwa_key(exe_low, "", item.arguments);
            bool is_proxy = (exe_low == "msedge_proxy.exe" || exe_low == "chrome_proxy.exe");
            std::string key = !pwa_key.empty()
                ? pwa_key
                : (is_proxy ? ("pwa_name:" + to_lower_ascii(item.name)) : to_lower_ascii(item.exe_name.empty() ? item.name : item.exe_name));
            if (key == "file explorer" || key == "explorer") {
                key = "explorer.exe";
            }
            item.id = (!pwa_key.empty() || is_proxy) ? ("pwa_" + key) : ("pinned_" + key);
            item.is_pinned = true;
            if (!added_id_lower.insert(item.id).second) return;

            cached_pinned_keys.push_back(key);
            cached_pinned.push_back(std::move(item));
        };

        // 1. Follow exact Windows 11 Taskband Registry Favorites order (includes UWP/Store apps like Spotify, Netflix, Terminal!)
        const auto& apps_index = get_apps_folder_index();
        for (const auto& tok : parse_taskband_favorites_registry()) {
            if (cached_pinned.size() >= 24) break;
            if (!tok.is_uwp) {
                if (!pin_dir.empty()) {
                    add_lnk_file(pin_dir / utf8_to_wide(tok.value));
                }
            } else {
                std::string low = to_lower_ascii(tok.value);
                std::string resolved_aumid = tok.value;
                std::string display_name;
                auto it = apps_index.find(low);
                if (it == apps_index.end()) {
                    size_t bang = low.find('!');
                    if (bang != std::string::npos) {
                        it = apps_index.find(low.substr(0, bang));
                    }
                }
                if (it != apps_index.end()) {
                    resolved_aumid = it->second.aumid;
                    display_name = it->second.display_name;
                } else {
                    if (resolved_aumid.find('!') == std::string::npos) {
                        resolved_aumid += "!App";
                    }
                    display_name = friendly_name_from_aumid(resolved_aumid);
                }
                std::string match_key = to_lower_ascii(display_name);
                DockAppItem item{};
                item.id = "pinned_uwp_" + to_lower_ascii(resolved_aumid);
                item.name = display_name;
                item.target_path = "shell:AppsFolder\\" + resolved_aumid;
                item.exe_name = match_key + ".exe";
                item.is_pinned = true;
                if (!added_id_lower.insert(item.id).second) continue;

                cached_pinned_keys.push_back(item.exe_name);
                cached_pinned.push_back(std::move(item));
            }
        }

        // 2. Append any remaining .lnk files in User Pinned\TaskBar not explicitly listed in Taskband binary
        std::error_code ec;
        if (!pin_dir.empty() && std::filesystem::exists(pin_dir, ec)) {
            for (const auto& entry : std::filesystem::directory_iterator(pin_dir, ec)) {
                if (cached_pinned.size() >= 24) break;
                if (!entry.is_regular_file(ec)) continue;
                auto ext = entry.path().extension().wstring();
                for (auto& ch : ext) ch = static_cast<wchar_t>(towlower(ch));
                if (ext != L".lnk") continue;
                add_lnk_file(entry.path());
            }
        }
    }

    std::vector<DockAppItem> apps = cached_pinned;
    std::unordered_map<std::string, size_t> pinned_exe_to_idx;
    for (size_t i = 0; i < cached_pinned_keys.size(); ++i) {
        pinned_exe_to_idx[cached_pinned_keys[i]] = i;
    }

    // 2. Running top-level windows (keep stable insertion order, NEVER shuffle by Z-order!)
    static std::vector<std::string> stable_running_order;
    std::unordered_map<std::string, DockAppItem> unpinned_map;

    struct EnumCtx {
        std::vector<DockAppItem>* pinned_apps;
        std::unordered_map<std::string, size_t>* pinned_map;
        std::unordered_map<std::string, DockAppItem>* unpinned_map;
        HWND foreground;
        DWORD self_pid;
    };
    EnumCtx ctx{ &apps, &pinned_exe_to_idx, &unpinned_map, GetForegroundWindow(), GetCurrentProcessId() };

    EnumWindows([](HWND hwnd, LPARAM lp) -> BOOL {
        auto* c = reinterpret_cast<EnumCtx*>(lp);
        if (!is_taskbar_window(hwnd)) return TRUE;

        DWORD pid = 0;
        GetWindowThreadProcessId(hwnd, &pid);
        if (pid == 0 || pid == c->self_pid) return TRUE;

        std::string exe_path = query_process_path(pid);
        if (exe_path.empty()) return TRUE;
        std::string exe = extract_filename(exe_path);
        std::string key = to_lower_ascii(exe);
        if (key == "textinputhost.exe" || key == "searchhost.exe" || key == "startmenuexperiencehost.exe"
            || key == "shellexperiencehost.exe" || key == "lockapp.exe") {
            return TRUE;
        }

        wchar_t title_buf[256]{};
        GetWindowTextW(hwnd, title_buf, 256);
        std::string title = wide_to_utf8(title_buf);

        std::string pwa_display_name;
        bool is_pwa = false;
        if (key == "msedge.exe" || key == "chrome.exe" || key == "brave.exe" || key == "vivaldi.exe" || key == "opera.exe") {
            std::string aumid = query_window_aumid(hwnd, &pwa_display_name);
            std::string pwa_key = extract_standalone_pwa_key(key, aumid, "");
            if (!pwa_key.empty()) {
                key = pwa_key;
                is_pwa = true;
            }
        }

        if (key == "applicationframehost.exe") {
            std::string uwp_path;
            if (resolve_uwp_child_process(hwnd, pid, uwp_path)) {
                exe_path = uwp_path;
                exe = extract_filename(exe_path);
                key = to_lower_ascii(exe);
            } else {
                // Suspended/minimized UWP frame without live child: key by window title so it still appears!
                key = "uwp_" + to_lower_ascii(title);
                exe = title;
            }
        }

        DockAppWindow w{};
        w.hwnd = reinterpret_cast<int64_t>(hwnd);
        w.title = title;
        w.is_active = (hwnd == c->foreground);
        w.is_minimized = (IsIconic(hwnd) != FALSE);

        auto pit = c->pinned_map->find(key);
        if (pit != c->pinned_map->end()) {
            auto& app = (*c->pinned_apps)[pit->second];
            app.is_running = true;
            if (w.is_active) app.is_active = true;
            if (app.target_path.empty()) app.target_path = exe_path;
            app.windows.push_back(std::move(w));
        } else {
            auto uit = c->unpinned_map->find(key);
            if (uit != c->unpinned_map->end()) {
                if (w.is_active) uit->second.is_active = true;
                uit->second.windows.push_back(std::move(w));
            } else {
                DockAppItem item{};
                item.id = is_pwa ? ("run_pwa_" + key) : ("running_" + key);
                if (is_pwa) {
                    item.name = !pwa_display_name.empty() ? pwa_display_name : (!title.empty() ? title : exe);
                } else {
                    size_t dot = exe.find_last_of('.');
                    item.name = (dot == std::string::npos) ? exe : exe.substr(0, dot);
                    if (!item.name.empty()) {
                        item.name[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(item.name[0])));
                    }
                }
                item.exe_name = exe;
                item.target_path = exe_path;
                item.is_pinned = false;
                item.is_running = true;
                item.is_active = w.is_active;
                item.windows.push_back(std::move(w));
                c->unpinned_map->emplace(key, std::move(item));
            }
        }
        return TRUE;
    }, reinterpret_cast<LPARAM>(&ctx));

    // Prune closed unpinned apps while preserving exact existing slot positions
    stable_running_order.erase(
        std::remove_if(stable_running_order.begin(), stable_running_order.end(),
            [&](const std::string& k) { return unpinned_map.find(k) == unpinned_map.end(); }),
        stable_running_order.end()
    );
    // Append newly opened unpinned apps to the right end in deterministic order
    std::vector<std::string> newly_opened;
    for (const auto& kv : unpinned_map) {
        if (std::find(stable_running_order.begin(), stable_running_order.end(), kv.first) == stable_running_order.end()) {
            newly_opened.push_back(kv.first);
        }
    }
    std::sort(newly_opened.begin(), newly_opened.end());
    for (auto& k : newly_opened) {
        stable_running_order.push_back(std::move(k));
    }

    for (const auto& k : stable_running_order) {
        if (apps.size() >= 32) break;
        auto it = unpinned_map.find(k);
        if (it != unpinned_map.end()) {
            apps.push_back(std::move(it->second));
        }
    }

    // Keep each app's window preview list in stable HWND order
    for (auto& a : apps) {
        std::sort(a.windows.begin(), a.windows.end(),
            [](const DockAppWindow& x, const DockAppWindow& y) { return x.hwnd < y.hwnd; });
    }

    return apps;
}

SystemTrayTelemetry query_standalone_telemetry() {
    SystemTrayTelemetry t{};
    SYSTEM_POWER_STATUS sps{};
    if (GetSystemPowerStatus(&sps)) {
        t.battery_present = (sps.BatteryFlag != 128 && sps.BatteryLifePercent <= 100);
        if (t.battery_present) {
            t.battery_percent = static_cast<int>(sps.BatteryLifePercent);
            t.battery_charging = (sps.ACLineStatus == 1) || ((sps.BatteryFlag & 8) != 0);
        }
    }
    t.wifi_connected = true;
    t.volume = 0.72f;
    t.muted = false;
    t.unread_notifs = 0;

    winrt::com_ptr<IMMDeviceEnumerator> enumerator;
    if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(enumerator.put()))) && enumerator) {
        winrt::com_ptr<IMMDevice> dev;
        if (SUCCEEDED(enumerator->GetDefaultAudioEndpoint(eRender, eConsole, dev.put())) && dev) {
            winrt::com_ptr<IAudioEndpointVolume> ep_vol;
            if (SUCCEEDED(dev->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(ep_vol.put()))) && ep_vol) {
                float vol = 0.72f;
                BOOL muted = FALSE;
                if (SUCCEEDED(ep_vol->GetMasterVolumeLevelScalar(&vol))) {
                    t.volume = std::clamp(vol, 0.0f, 1.0f);
                }
                if (SUCCEEDED(ep_vol->GetMute(&muted))) {
                    t.muted = (muted != FALSE);
                }
            }
        }
    }
    return t;
}

void standalone_launch_app(const DockAppItem& app) {
    AllowSetForegroundWindow(ASFW_ANY);
    if (!app.lnk_path.empty()) {
        std::wstring lnk = utf8_to_wide(app.lnk_path);
        // .lnk shortcuts embed their own arguments; lpParameters MUST be nullptr for ShellExecuteW
        HINSTANCE res = ShellExecuteW(nullptr, L"open", lnk.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        if (reinterpret_cast<INT_PTR>(res) > 32) return;
    }
    if (!app.target_path.empty()) {
        std::wstring exe = utf8_to_wide(app.target_path);
        std::wstring args = utf8_to_wide(app.arguments);
        ShellExecuteW(nullptr, L"open", exe.c_str(), args.empty() ? nullptr : args.c_str(), nullptr, SW_SHOWNORMAL);
    }
}

void standalone_activate_or_toggle_window(int64_t hwnd_val) {
    HWND hwnd = reinterpret_cast<HWND>(hwnd_val);
    if (!hwnd || !IsWindow(hwnd)) return;

    HWND fg = GetForegroundWindow();
    if (fg == hwnd && !IsIconic(hwnd)) {
        ShowWindowAsync(hwnd, SW_MINIMIZE);
        return;
    }

    AllowSetForegroundWindow(ASFW_ANY);
    if (IsIconic(hwnd)) {
        ShowWindow(hwnd, SW_RESTORE);
    }

    DWORD fg_tid = fg ? GetWindowThreadProcessId(fg, nullptr) : 0;
    DWORD cur_tid = GetCurrentThreadId();
    bool attached = (fg_tid != 0 && fg_tid != cur_tid) && (AttachThreadInput(cur_tid, fg_tid, TRUE) != FALSE);

    BringWindowToTop(hwnd);
    if (!SetForegroundWindow(hwnd)) {
        // Windows foreground lock fallback: momentary synthetic Alt release unlocks SetForegroundWindow
        keybd_event(VK_MENU, 0, KEYEVENTF_EXTENDEDKEY, 0);
        keybd_event(VK_MENU, 0, KEYEVENTF_EXTENDEDKEY | KEYEVENTF_KEYUP, 0);
        SetForegroundWindow(hwnd);
    }
    SwitchToThisWindow(hwnd, TRUE);

    if (attached) {
        AttachThreadInput(cur_tid, fg_tid, FALSE);
    }
}

void standalone_close_window(int64_t hwnd_val) {
    HWND hwnd = reinterpret_cast<HWND>(hwnd_val);
    if (!hwnd || !IsWindow(hwnd)) return;
    PostMessageW(hwnd, WM_CLOSE, 0, 0);
}

} // namespace gili
