#include "flyouts/flyout_os_scanner.h"
#include "core/i18n.h"

#include <Windows.h>
#include <ShlObj.h>
#include <shellapi.h>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <unordered_set>

namespace gili {

namespace fs = std::filesystem;

namespace {

std::string w2u8(const std::wstring& ws) {
    if (ws.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, ws.c_str(), static_cast<int>(ws.size()), nullptr, 0, nullptr, nullptr);
    if (n <= 0) return {};
    std::string out(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, ws.c_str(), static_cast<int>(ws.size()), out.data(), n, nullptr, nullptr);
    return out;
}

std::wstring u82w(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return {};
    std::wstring out(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), out.data(), n);
    return out;
}

std::string lower_ascii(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (unsigned char c : s) out.push_back(static_cast<char>(std::tolower(c)));
    return out;
}

bool is_junk_shortcut_name(const std::string& low) {
    return low.find("uninstall") != std::string::npos
        || low.find("readme") != std::string::npos
        || low.find("help") != std::string::npos
        || low.find("documentation") != std::string::npos
        || low.find("manual") != std::string::npos
        || low.find("release notes") != std::string::npos
        || low.find("website") != std::string::npos;
}

int app_priority_score(const std::string& low) {
    if (low.find("edge") != std::string::npos || low.find("chrome") != std::string::npos || low.find("firefox") != std::string::npos) return 0;
    if (low.find("visual studio code") != std::string::npos || low.find("terminal") != std::string::npos) return 1;
    if (low.find("file explorer") != std::string::npos || low.find("notepad") != std::string::npos) return 2;
    if (low.find("spotify") != std::string::npos || low.find("discord") != std::string::npos || low.find("whatsapp") != std::string::npos) return 3;
    if (low.find("word") != std::string::npos || low.find("excel") != std::string::npos || low.find("powerpoint") != std::string::npos) return 4;
    if (low.find("settings") != std::string::npos || low.find("calculator") != std::string::npos || low.find("paint") != std::string::npos) return 5;
    return 10;
}

std::string classify_file_kind(const std::string& ext_low) {
    if (ext_low.empty()) return "folder";
    if (ext_low == ".png" || ext_low == ".jpg" || ext_low == ".jpeg" || ext_low == ".webp" || ext_low == ".gif" || ext_low == ".svg") {
        return "image";
    }
    if (ext_low == ".ts" || ext_low == ".tsx" || ext_low == ".js" || ext_low == ".rs" || ext_low == ".cpp" || ext_low == ".h"
        || ext_low == ".py" || ext_low == ".json" || ext_low == ".css" || ext_low == ".html") {
        return "code";
    }
    return "doc";
}

std::string format_relative_time_id(uint64_t age_sec) {
    if (age_sec < 120) return tr("Baru saja", "Just now");
    if (age_sec < 3600) return std::to_string(age_sec / 60) + tr(" mnt lalu", " min ago");
    if (age_sec < 86400) return std::to_string(age_sec / 3600) + tr(" jam lalu", " hr ago");
    if (age_sec < 172800) return tr("Kemarin", "Yesterday");
    return std::to_string(age_sec / 86400) + tr(" hari lalu", "d ago");
}

std::string url_encode(const std::string& s) {
    static const char* kHex = "0123456789ABCDEF";
    std::string out;
    out.reserve(s.size() * 2);
    for (unsigned char c : s) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
            out.push_back(static_cast<char>(c));
        } else if (c == ' ') {
            out.push_back('+');
        } else {
            out.push_back('%');
            out.push_back(kHex[(c >> 4) & 0x0F]);
            out.push_back(kHex[c & 0x0F]);
        }
    }
    return out;
}

void collect_shortcuts_from_dir(
    const fs::path& dir,
    int depth,
    std::unordered_set<std::string>& seen,
    std::vector<StartAppItem>& out,
    size_t max_count
) {
    if (depth > 2 || out.size() >= max_count) return;
    std::error_code ec;
    if (!fs::exists(dir, ec) || !fs::is_directory(dir, ec)) return;
    for (const auto& entry : fs::directory_iterator(dir, fs::directory_options::skip_permission_denied, ec)) {
        if (out.size() >= max_count) break;
        if (entry.is_directory(ec)) {
            collect_shortcuts_from_dir(entry.path(), depth + 1, seen, out, max_count);
            continue;
        }
        if (!entry.is_regular_file(ec)) continue;
        std::string ext = lower_ascii(w2u8(entry.path().extension().wstring()));
        if (ext != ".lnk") continue;
        std::string name = w2u8(entry.path().stem().wstring());
        std::string low = lower_ascii(name);
        if (name.empty() || is_junk_shortcut_name(low) || seen.count(low)) continue;
        seen.insert(low);
        std::string full = w2u8(entry.path().wstring());
        out.push_back({ "lnk_" + low, name, full, full, "" });
    }
}

} // namespace

std::string query_windows_username() {
    wchar_t buf[256]{};
    DWORD len = 256;
    if (GetUserNameW(buf, &len) && len > 1) {
        return w2u8(std::wstring(buf, len - 1));
    }
    return "Pengguna Windows";
}

std::vector<StartAppItem> scan_windows_start_apps(size_t max_count) {
    std::vector<StartAppItem> items;
    std::unordered_set<std::string> seen;

    PWSTR p_user = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Programs, 0, nullptr, &p_user)) && p_user) {
        collect_shortcuts_from_dir(fs::path(p_user), 0, seen, items, max_count * 2);
        CoTaskMemFree(p_user);
    }
    PWSTR p_common = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_CommonPrograms, 0, nullptr, &p_common)) && p_common) {
        collect_shortcuts_from_dir(fs::path(p_common), 0, seen, items, max_count * 2);
        CoTaskMemFree(p_common);
    }

    std::sort(items.begin(), items.end(), [](const StartAppItem& a, const StartAppItem& b) {
        std::string la = lower_ascii(a.name);
        std::string lb = lower_ascii(b.name);
        int pa = app_priority_score(la);
        int pb = app_priority_score(lb);
        if (pa != pb) return pa < pb;
        return la < lb;
    });
    if (items.size() > max_count) items.resize(max_count);
    return items;
}

std::vector<RecentFileData> scan_windows_recent_files(size_t max_count) {
    struct EntryWithTime {
        RecentFileData data;
        uint64_t mtime = 0;
    };
    std::vector<EntryWithTime> entries;

    PWSTR p_rec = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_Recent, 0, nullptr, &p_rec)) || !p_rec) {
        return {};
    }
    fs::path rec_dir(p_rec);
    CoTaskMemFree(p_rec);

    FILETIME now_ft{};
    GetSystemTimeAsFileTime(&now_ft);
    ULARGE_INTEGER now_u{};
    now_u.LowPart = now_ft.dwLowDateTime;
    now_u.HighPart = now_ft.dwHighDateTime;

    std::error_code ec;
    for (const auto& entry : fs::directory_iterator(rec_dir, fs::directory_options::skip_permission_denied, ec)) {
        if (!entry.is_regular_file(ec)) continue;
        std::string ext = lower_ascii(w2u8(entry.path().extension().wstring()));
        if (ext != ".lnk") continue;
        std::string stem = w2u8(entry.path().stem().wstring());
        if (stem.empty()) continue;

        WIN32_FILE_ATTRIBUTE_DATA fad{};
        uint64_t mtime = 0;
        uint64_t age_sec = 0;
        if (GetFileAttributesExW(entry.path().c_str(), GetFileExInfoStandard, &fad)) {
            ULARGE_INTEGER fu{};
            fu.LowPart = fad.ftLastWriteTime.dwLowDateTime;
            fu.HighPart = fad.ftLastWriteTime.dwHighDateTime;
            mtime = fu.QuadPart;
            if (now_u.QuadPart > mtime) {
                age_sec = (now_u.QuadPart - mtime) / 10000000ULL;
            }
        }

        // Stem often looks like "report.pdf" or "src" (original filename before .lnk)
        std::string inner_ext;
        size_t dot = stem.rfind('.');
        if (dot != std::string::npos && dot > 0 && stem.size() - dot <= 6) {
            inner_ext = lower_ascii(stem.substr(dot));
        }

        RecentFileData rd{};
        rd.name = stem;
        rd.path = w2u8(entry.path().wstring());
        rd.folder = "Terbaru";
        rd.kind = classify_file_kind(inner_ext);
        rd.relative_time = format_relative_time_id(age_sec);
        entries.push_back({ std::move(rd), mtime });
    }

    std::sort(entries.begin(), entries.end(), [](const EntryWithTime& a, const EntryWithTime& b) {
        return a.mtime > b.mtime;
    });

    std::vector<RecentFileData> out;
    out.reserve(std::min(max_count, entries.size()));
    for (size_t i = 0; i < entries.size() && i < max_count; ++i) {
        out.push_back(std::move(entries[i].data));
    }
    return out;
}

bool execute_native_flyout_os_action(const FlyoutActionEvent& ev) {
    if (ev.action == "launch_app" || ev.action == "open_file" || ev.action == "open_setting" || ev.action == "open_account") {
        std::wstring target = u82w(ev.extra.empty() ? ev.id : ev.extra);
        if (!target.empty()) {
            ShellExecuteW(nullptr, L"open", target.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            return true;
        }
        return false;
    }
    if (ev.action == "open_web") {
        std::string url = ev.extra.empty()
            ? std::string("https://www.google.com")
            : ("https://www.google.com/search?q=" + url_encode(ev.extra));
        std::wstring wurl = u82w(url);
        ShellExecuteW(nullptr, L"open", wurl.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        return true;
    }
    if (ev.target == "start" && ev.action == "power_action") {
        if (ev.id == "lock") {
            LockWorkStation();
            return true;
        }
        if (ev.id == "sleep") {
            ShellExecuteW(nullptr, L"open", L"rundll32.exe", L"powrprof.dll,SetSuspendState 0,1,0", nullptr, SW_HIDE);
            return true;
        }
        if (ev.id == "restart") {
            ShellExecuteW(nullptr, L"open", L"shutdown.exe", L"/r /t 0", nullptr, SW_HIDE);
            return true;
        }
        if (ev.id == "shutdown") {
            ShellExecuteW(nullptr, L"open", L"shutdown.exe", L"/s /t 0", nullptr, SW_HIDE);
            return true;
        }
    }
    return false;
}

} // namespace gili
