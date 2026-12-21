#include "notch/notch_window.h"
#include "core/crash_guard.h"
#include "core/i18n.h"
#include "notch/notch_app_logos.h"
#include "notch/notch_geometry.h"
#include "notch/notch_idle_glyphs.h"
#include "notch/notch_idle_styles.h"
#include "notch/notch_ipc.h"
#include "notch/notch_lucide_icons.h"
#include "notch/notch_lyrics_renderer.h"
#include "notch/notch_media_panel.h"
#include "notch/notch_media_queue_view.h"
#include "notch/notch_notif_banner.h"
#include "notch/notch_panel_frame.h"
#include "notch/notch_settings_color_picker.h"
#include "notch/notch_tab_order.h"
#include "notch/notch_todo_calendar.h"
#include "render/concave_ears.h"

#include <commdlg.h>
#include <dwmapi.h>
#include <ole2.h>
#include <shellapi.h>
#include <shlobj.h>
#include <wincodec.h>

#include <windows.graphics.directx.h>
#include <windows.ui.composition.interop.h>
#include <winrt/Windows.Foundation.Numerics.h>
#include <winrt/Windows.Graphics.DirectX.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace gili {

namespace {

constexpr wchar_t kNotchClassName[] = L"GiliNativeNotchWindowClass";
constexpr UINT_PTR kNotchAnimTimerId = 410;

const char* notch_tab_title(int idx) {
    static const char* kTitlesId[kNotchTabCount] = {
        "Sedang Diputar", "Pusat Kontrol", "Daftar Tugas", "Pomodoro", "Rak File",
        "Monitor Sistem", "Mixer Volume", "Catatan Mini", "Papan Klip", "Pengingat Minum", "Sholat", "AI Chat"
    };
    static const char* kTitlesEn[kNotchTabCount] = {
        "Now Playing", "Control Center", "To-Do List", "Pomodoro", "Drop Shelf",
        "System Monitor", "Volume Mixer", "Mini Notes", "Clipboard", "Water Reminder", "Prayer", "AI Chat"
    };
    int i = std::clamp(idx, 0, kNotchTabCount - 1);
    return is_id_ui() ? kTitlesId[i] : kTitlesEn[i];
}

std::string notch_utf16_char_to_utf8(wchar_t ch) {
    wchar_t buf[2] = { ch, 0 };
    int n = WideCharToMultiByte(CP_UTF8, 0, buf, 1, nullptr, 0, nullptr, nullptr);
    if (n <= 0) return {};
    std::string out(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, buf, 1, out.data(), n, nullptr, nullptr);
    return out;
}

void notch_pop_utf8_codepoint(std::string& s) {
    while (!s.empty()) {
        unsigned char b = static_cast<unsigned char>(s.back());
        s.pop_back();
        if ((b & 0xC0) != 0x80) break;
    }
}

void notch_pop_utf8_word(std::string& s) {
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\n')) {
        s.pop_back();
    }
    while (!s.empty() && s.back() != ' ' && s.back() != '\t' && s.back() != '\n') {
        notch_pop_utf8_codepoint(s);
    }
}

void notch_utf8_truncate_bytes(std::string& s, size_t max_bytes) {
    if (s.size() <= max_bytes) return;
    size_t cut = max_bytes;
    while (cut > 0 && (static_cast<unsigned char>(s[cut]) & 0xC0) == 0x80) {
        --cut;
    }
    s.resize(cut);
}

std::string notch_ai_reply_toast_preview(const NotchAiChatState& st) {
    for (auto it = st.messages.rbegin(); it != st.messages.rend(); ++it) {
        if (it->role != "assistant") continue;
        std::string raw = it->content;
        std::string clean;
        clean.reserve(std::min<size_t>(raw.size(), 96));
        bool prev_space = true;
        for (size_t i = 0; i < raw.size() && clean.size() < 92; ++i) {
            unsigned char c = static_cast<unsigned char>(raw[i]);
            if (c == '\r' || c == '\n' || c == '\t') {
                if (!prev_space) {
                    clean.push_back(' ');
                    prev_space = true;
                }
                continue;
            }
            if (c == '#' || c == '*' || c == '`' || c == '~') continue;
            if (c == '>' && prev_space) continue;
            if (c == ' ') {
                if (!prev_space) {
                    clean.push_back(' ');
                    prev_space = true;
                }
                continue;
            }
            clean.push_back(static_cast<char>(c));
            prev_space = false;
        }
        while (!clean.empty() && clean.back() == ' ') clean.pop_back();
        if (!clean.empty()) {
            if (clean.size() > 74) {
                notch_utf8_truncate_bytes(clean, 72);
                while (!clean.empty() && clean.back() == ' ') clean.pop_back();
                clean += "\xE2\x80\xA6";
            }
            return clean;
        }
        if (!it->actions.empty() && !it->actions.front().message.empty()) {
            return it->actions.front().message;
        }
        break;
    }
    return tr("Jawaban AI siap dibaca", "AI response is ready");
}

size_t ai_utf8_prev_cp(const std::string& s, size_t pos) {
    pos = std::min(pos, s.size());
    if (pos == 0) return 0;
    --pos;
    while (pos > 0 && (static_cast<unsigned char>(s[pos]) & 0xC0) == 0x80) --pos;
    return pos;
}

size_t ai_utf8_next_cp(const std::string& s, size_t pos) {
    pos = std::min(pos, s.size());
    if (pos >= s.size()) return s.size();
    ++pos;
    while (pos < s.size() && (static_cast<unsigned char>(s[pos]) & 0xC0) == 0x80) ++pos;
    return pos;
}

void ai_input_insert_utf8(NotchAiChatState& st, std::string chunk) {
    if (st.input_all_selected) {
        st.input_text.clear();
        st.input_cursor = 0;
        st.input_all_selected = false;
    }
    st.input_cursor = std::min(st.input_cursor, st.input_text.size());
    size_t rem = 1500 - std::min<size_t>(1500, st.input_text.size());
    notch_utf8_truncate_bytes(chunk, rem);
    if (chunk.empty()) return;
    st.input_text.insert(st.input_cursor, chunk);
    st.input_cursor += chunk.size();
}

void ai_input_backspace(NotchAiChatState& st) {
    if (st.input_all_selected) {
        st.input_text.clear();
        st.input_cursor = 0;
        st.input_all_selected = false;
        return;
    }
    st.input_cursor = std::min(st.input_cursor, st.input_text.size());
    if (st.input_cursor == 0) return;
    size_t prev = ai_utf8_prev_cp(st.input_text, st.input_cursor);
    st.input_text.erase(prev, st.input_cursor - prev);
    st.input_cursor = prev;
}

void ai_input_delete_fwd(NotchAiChatState& st) {
    if (st.input_all_selected) {
        st.input_text.clear();
        st.input_cursor = 0;
        st.input_all_selected = false;
        return;
    }
    st.input_cursor = std::min(st.input_cursor, st.input_text.size());
    if (st.input_cursor >= st.input_text.size()) return;
    size_t next = ai_utf8_next_cp(st.input_text, st.input_cursor);
    st.input_text.erase(st.input_cursor, next - st.input_cursor);
}

void ai_input_backspace_word(NotchAiChatState& st) {
    if (st.input_all_selected) {
        st.input_text.clear();
        st.input_cursor = 0;
        st.input_all_selected = false;
        return;
    }
    st.input_cursor = std::min(st.input_cursor, st.input_text.size());
    size_t pos = st.input_cursor;
    while (pos > 0 && (st.input_text[pos - 1] == ' ' || st.input_text[pos - 1] == '\t')) --pos;
    while (pos > 0 && st.input_text[pos - 1] != ' ' && st.input_text[pos - 1] != '\t') {
        pos = ai_utf8_prev_cp(st.input_text, pos);
    }
    st.input_text.erase(pos, st.input_cursor - pos);
    st.input_cursor = pos;
}

bool notch_copy_text_to_clipboard(HWND hwnd, const std::string& utf8) {
    if (utf8.empty()) return false;
    int wn = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), static_cast<int>(utf8.size()), nullptr, 0);
    if (wn <= 0) return false;
    if (!OpenClipboard(hwnd)) return false;
    EmptyClipboard();
    HGLOBAL hmem = GlobalAlloc(GMEM_MOVEABLE, static_cast<size_t>(wn + 1) * sizeof(wchar_t));
    if (hmem) {
        if (auto* ptr = static_cast<wchar_t*>(GlobalLock(hmem))) {
            MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), static_cast<int>(utf8.size()), ptr, wn);
            ptr[wn] = L'\0';
            GlobalUnlock(hmem);
            SetClipboardData(CF_UNICODETEXT, hmem);
        } else {
            GlobalFree(hmem);
        }
    }
    CloseClipboard();
    return true;
}

bool notch_copy_files_to_clipboard(HWND hwnd, const std::vector<std::string>& paths) {
    if (paths.empty()) return false;
    std::vector<wchar_t> multi_sz;
    for (const auto& p : paths) {
        if (p.empty()) continue;
        int wn = MultiByteToWideChar(CP_UTF8, 0, p.c_str(), static_cast<int>(p.size()), nullptr, 0);
        if (wn <= 0) continue;
        size_t off = multi_sz.size();
        multi_sz.resize(off + static_cast<size_t>(wn) + 1, L'\0');
        MultiByteToWideChar(CP_UTF8, 0, p.c_str(), static_cast<int>(p.size()), multi_sz.data() + off, wn);
    }
    if (multi_sz.empty()) return false;
    multi_sz.push_back(L'\0'); // double-NUL terminator for DROPFILES

    const size_t total_bytes = sizeof(DROPFILES) + multi_sz.size() * sizeof(wchar_t);
    HGLOBAL hmem = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, total_bytes);
    if (!hmem) return false;
    auto* df = static_cast<DROPFILES*>(GlobalLock(hmem));
    if (!df) { GlobalFree(hmem); return false; }
    df->pFiles = sizeof(DROPFILES);
    df->fWide = TRUE;
    std::memcpy(reinterpret_cast<uint8_t*>(df) + sizeof(DROPFILES), multi_sz.data(), multi_sz.size() * sizeof(wchar_t));
    GlobalUnlock(hmem);

    if (!OpenClipboard(hwnd)) {
        GlobalFree(hmem);
        return false;
    }
    EmptyClipboard();
    if (!SetClipboardData(CF_HDROP, hmem)) {
        GlobalFree(hmem);
    }
    CloseClipboard();
    return true;
}
constexpr UINT_PTR kNotchClockTimerId = 411;
constexpr UINT_PTR kNotchMediaTimerId = 412;
constexpr UINT_PTR kNotchCollapseTimerId = 413;
constexpr UINT_PTR kNotchForegroundTimerId = 414;
constexpr UINT_PTR kNotchCompactHoverTimerId = 415;
constexpr UINT_PTR kNotchReplayTimerId = 416;
constexpr UINT_PTR kNotchClickOutsideTimerId = 417;
constexpr UINT_PTR kNotchRevealFallbackTimerId = 418;
constexpr UINT_PTR kNotchHudExpiryTimerId = 419;
constexpr UINT_PTR kNotchOpticalCaptureTimerId = 420;
constexpr UINT_PTR kNotchCaptureDetectTimerId = 421;
constexpr UINT kMsgNotchVsyncTick = WM_APP + 77;
constexpr UINT kMsgNotchSmtcUpdate = WM_APP + 78;
constexpr UINT kMsgNotchLyricsUpdate = WM_APP + 79;

std::string normalize_track_title_lower(const std::string& s) {
    size_t b = 0;
    while (b < s.size() && (s[b] == ' ' || s[b] == '\t' || s[b] == '\r' || s[b] == '\n')) ++b;
    size_t e = s.size();
    while (e > b && (s[e - 1] == ' ' || s[e - 1] == '\t' || s[e - 1] == '\r' || s[e - 1] == '\n')) --e;
    std::string out;
    out.reserve(e - b);
    for (size_t i = b; i < e; ++i) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        out.push_back((c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : static_cast<char>(c));
    }
    return out;
}

std::string query_exe_basename_lower(DWORD pid) {
    HANDLE hproc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!hproc) return {};
    wchar_t buf[MAX_PATH * 2]{};
    DWORD len = static_cast<DWORD>(sizeof(buf) / sizeof(buf[0]));
    std::string out;
    if (QueryFullProcessImageNameW(hproc, 0, buf, &len) && len > 0) {
        std::wstring full(buf, len);
        size_t sep = full.find_last_of(L"\\/");
        std::wstring base = (sep != std::wstring::npos) ? full.substr(sep + 1) : full;
        out.reserve(base.size());
        for (wchar_t ch : base) {
            if (ch >= L'A' && ch <= L'Z') out.push_back(static_cast<char>(ch - L'A' + L'a'));
            else if (ch < 128) out.push_back(static_cast<char>(ch));
        }
    }
    CloseHandle(hproc);
    return out;
}

bool is_shell_or_desktop_window(HWND hwnd, const std::string& exe_lower) {
    wchar_t cls[128]{};
    int n = GetClassNameW(hwnd, cls, 128);
    if (n > 0) {
        std::wstring c(cls, static_cast<size_t>(n));
        if (c == L"Progman" || c == L"WorkerW" || c == L"Shell_TrayWnd" ||
            c == L"Shell_SecondaryTrayWnd" || c == L"NotifyIconOverflowWindow" ||
            c == L"TaskListThumbnailWnd" || c == L"Windows.UI.Core.CoreWindow") {
            return true;
        }
    }
    return exe_lower == "searchhost.exe" || exe_lower == "startmenuexperiencehost.exe" ||
           exe_lower == "shellexperiencehost.exe" || exe_lower == "textinputhost.exe" ||
           exe_lower == "lockapp.exe" || exe_lower == "widgets.exe" ||
           exe_lower == "wallpaper32.exe" || exe_lower == "wallpaper64.exe" ||
           exe_lower == "lively.exe" || exe_lower == "rainmeter.exe";
}

bool is_browser_exe_lower(const std::string& exe_lower) {
    return exe_lower == "chrome.exe" || exe_lower == "msedge.exe" ||
           exe_lower == "brave.exe" || exe_lower == "firefox.exe" ||
           exe_lower == "opera.exe" || exe_lower == "vivaldi.exe" ||
           exe_lower == "zen.exe" || exe_lower == "arc.exe" ||
           exe_lower == "waterfox.exe" || exe_lower == "floorp.exe" ||
           exe_lower == "chromium.exe" || exe_lower == "thorium.exe" ||
           exe_lower == "librewolf.exe";
}

bool is_window_maximized_or_full_workarea(HWND fg, const std::string& exe_lower) {
    if (IsZoomed(fg)) return true;
    if (exe_lower == "explorer.exe" || GetWindowTextLengthW(fg) <= 0) return false;
    RECT rc{};
    if (!GetWindowRect(fg, &rc)) return false;
    HMONITOR hmon = MonitorFromWindow(fg, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoW(hmon, &mi)) return false;
    const RECT& wr = mi.rcWork;
    const RECT& mr = mi.rcMonitor;
    bool work_max = (rc.left <= wr.left + 2 && rc.top <= wr.top + 2 && rc.right >= wr.right - 2 && rc.bottom >= wr.bottom - 2);
    bool full_mon = (rc.left <= mr.left + 2 && rc.top <= mr.top + 2 && rc.right >= mr.right - 2 && rc.bottom >= mr.bottom - 2);
    return work_max || full_mon;
}

bool is_own_app_window(HWND h, DWORD self_pid) {
    if (!h || !IsWindowVisible(h) || IsIconic(h)) return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    if (pid == 0 || pid != self_pid) return false;
    LONG_PTR ex = GetWindowLongPtrW(h, GWL_EXSTYLE);
    if (ex & (WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE)) return false;
    RECT r{};
    if (!GetWindowRect(h, &r) || (r.right - r.left) < 40 || (r.bottom - r.top) < 40) return false;
    return true;
}

HWND find_active_user_window(DWORD self_pid) {
    HWND fg = GetForegroundWindow();
    auto is_valid_candidate = [self_pid](HWND h) -> bool {
        if (!h || !IsWindowVisible(h) || IsIconic(h)) return false;
        DWORD pid = 0;
        GetWindowThreadProcessId(h, &pid);
        if (pid == 0 || pid == self_pid) return false;
        LONG_PTR ex = GetWindowLongPtrW(h, GWL_EXSTYLE);
        if (ex & WS_EX_TOOLWINDOW) return false;
        RECT r{};
        if (!GetWindowRect(h, &r) || (r.right - r.left) < 40 || (r.bottom - r.top) < 40) return false;
        std::string exe = query_exe_basename_lower(pid);
        if (is_shell_or_desktop_window(h, exe)) return false;
        return true;
    };
    if (fg) {
        DWORD fg_pid = 0;
        GetWindowThreadProcessId(fg, &fg_pid);
        if (fg_pid != 0 && fg_pid != self_pid) {
            return is_valid_candidate(fg) ? fg : nullptr;
        }
        // Normal Gili windows (e.g. Gili Settings) must never fall through to background browsers/apps
        if (is_own_app_window(fg, self_pid)) {
            return nullptr;
        }
        // Only when a Gili overlay/tool window (Notch/Taskbar/Flyout) is foreground, inspect the topmost window behind it
        struct SearchCtx { DWORD self_pid; HWND found; };
        SearchCtx ctx{ self_pid, nullptr };
        EnumWindows([](HWND h, LPARAM lparam) -> BOOL {
            auto* c = reinterpret_cast<SearchCtx*>(lparam);
            if (!IsWindowVisible(h) || IsIconic(h)) return TRUE;
            DWORD cloaked = 0;
            if (SUCCEEDED(DwmGetWindowAttribute(h, DWMWA_CLOAKED, &cloaked, sizeof(cloaked))) && cloaked != 0) {
                return TRUE;
            }
            DWORD pid = 0;
            GetWindowThreadProcessId(h, &pid);
            if (pid == 0) return TRUE;
            LONG_PTR ex = GetWindowLongPtrW(h, GWL_EXSTYLE);
            if (ex & WS_EX_TOOLWINDOW) return TRUE;
            RECT r{};
            if (!GetWindowRect(h, &r) || (r.right - r.left) < 40 || (r.bottom - r.top) < 40) return TRUE;
            if (pid == c->self_pid) {
                // Stop if a normal Gili app window (Settings) sits directly behind our overlay
                if (!(ex & WS_EX_NOACTIVATE)) {
                    c->found = nullptr;
                    return FALSE;
                }
                return TRUE;
            }
            if (GetWindowTextLengthW(h) <= 0) return TRUE;
            std::string exe = query_exe_basename_lower(pid);
            if (is_shell_or_desktop_window(h, exe)) return TRUE;
            c->found = h;
            return FALSE;
        }, reinterpret_cast<LPARAM>(&ctx));
        return ctx.found;
    }
    return nullptr;
}

namespace wuc = winrt::Windows::UI::Composition;
namespace wfn = winrt::Windows::Foundation::Numerics;
namespace wgd = winrt::Windows::Graphics::DirectX;

void enable_notch_host_backdrop_dwm(HWND hwnd) {
    if (!hwnd) return;
    DWMNCRENDERINGPOLICY ncrp = DWMNCRP_DISABLED;
    DwmSetWindowAttribute(hwnd, DWMWA_NCRENDERING_POLICY, &ncrp, sizeof(ncrp));
    BOOL use_host = TRUE;
    DwmSetWindowAttribute(hwnd, 17 /* DWMWA_USE_HOSTBACKDROPBRUSH */, &use_host, sizeof(use_host));
    MARGINS m{ -1, -1, -1, -1 };
    DwmExtendFrameIntoClientArea(hwnd, &m);
}

bool query_os_host_backdrop_allowed() {
    DWORD transparency = 1;
    DWORD cb = sizeof(transparency);
    if (RegGetValueW(
            HKEY_CURRENT_USER,
            L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
            L"EnableTransparency",
            RRF_RT_REG_DWORD,
            nullptr,
            &transparency,
            &cb) == ERROR_SUCCESS && transparency == 0) {
        return false;
    }
    SYSTEM_POWER_STATUS sps{};
    if (GetSystemPowerStatus(&sps) && sps.SystemStatusFlag != 0) {
        // Windows Battery Saver disables WinRT HostBackdropBrush, turning it opaque black on laptops
        return false;
    }
    return true;
}

} // namespace

NotchWindow::~NotchWindow() {
    destroy();
}

bool NotchWindow::create(
    HINSTANCE hinst,
    DCompSharedDevice& shared,
    const MonitorDescriptor& mon,
    const NotchConfig& cfg,
    bool demo_mode,
    bool is_secondary
) {
    hinst_ = hinst;
    shared_ = &shared;
    mon_ = mon;
    cfg_ = cfg;
    demo_mode_ = demo_mode;
    is_secondary_instance_ = is_secondary;
    dpr_ = mon.dpi_scale > 0.1f ? mon.dpi_scale : 1.0f;

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = &NotchWindow::wnd_proc;
    wc.hInstance = hinst_;
    wc.lpszClassName = kNotchClassName;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    RegisterClassExW(&wc);

    refresh_os_light_theme();
    sync_canvas_bounds();
    NotchRectPx rc = compute_notch_window_rect(
        cfg_,
        mon_.bounds.left,
        mon_.bounds.top,
        mon_.bounds.width(),
        mon_.bounds.height(),
        canvas_w_dip_,
        canvas_h_dip_,
        dpr_
    );

    DWORD ex_style = WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOREDIRECTIONBITMAP;
    if (!demo_mode_) {
        ex_style |= WS_EX_NOACTIVATE;
    }

    DWORD win_style = demo_mode_ ? (WS_POPUP | WS_VISIBLE) : WS_POPUP;
    pending_initial_reveal_ = !demo_mode_;
    has_received_initial_config_ = demo_mode_;

    hwnd_ = CreateWindowExW(
        ex_style,
        kNotchClassName,
        L"Gili Native Notch",
        win_style,
        rc.x, rc.y, rc.w, rc.h,
        nullptr, nullptr, hinst_, this
    );
    if (!hwnd_) return false;
    win_screen_x_ = rc.x;
    win_screen_y_ = rc.y;

    enable_notch_host_backdrop_dwm(hwnd_);
    os_backdrop_allowed_ = query_os_host_backdrop_allowed();
    if (!demo_mode_) {
        liquid_glass_.attach(hwnd_, mon_);
    }

    if (!attach_dcomp()) {
        destroy();
        return false;
    }

    refresh_clock_if_needed();
    frame_state_.title = notch_tab_title(frame_state_.current_tab_idx);
    if (demo_mode_) {
        populate_demo_media_with_syllable_lyrics(media_);
        populate_demo_control_center_state(control_);
        populate_demo_todo_state(todo_);
        populate_demo_dropshelf_state(shelf_);
        populate_demo_volume_mixer_state(mixer_);
        populate_demo_notif_state(notifs_);
        populate_demo_notes_state(notes_);
        populate_demo_clipboard_state(clip_);
        populate_demo_water_state(water_);
        populate_demo_prayer_state(prayer_);
        populate_demo_ai_chat_state(ai_chat_);
        frame_state_.unread_notifs = notif_unread_count(notifs_);
    }
    sysmon_sample_live_tick(sysmon_);
    ChangeWindowMessageFilterEx(hwnd_, WM_DROPFILES, MSGFLT_ALLOW, nullptr);
    ChangeWindowMessageFilterEx(hwnd_, 0x0049, MSGFLT_ALLOW, nullptr); // WM_COPYGLOBALDATA
    NotchDropTargetCallbacks drop_cbs{};
    drop_cbs.can_accept = [this]() { return !is_shelf_dragging_out_; };
    drop_cbs.on_drag_enter = [this]() { on_file_drag_enter(); };
    drop_cbs.on_drag_leave = [this]() { on_file_drag_leave(); };
    drop_cbs.on_drop = [this](std::vector<std::string> paths) { on_file_drop(std::move(paths)); };
    ole_drop_target_ = new NotchOleDropTarget(std::move(drop_cbs));
    if (SUCCEEDED(RegisterDragDrop(hwnd_, ole_drop_target_))) {
        ole_drop_registered_ = true;
    } else {
        ole_drop_target_->detach();
        ole_drop_target_->Release();
        ole_drop_target_ = nullptr;
        ole_drop_registered_ = false;
        DragAcceptFiles(hwnd_, TRUE);
    }
    if (!is_secondary_instance_) {
        AddClipboardFormatListener(hwnd_);
    }
    QueryPerformanceFrequency(&qpc_freq_);
    DEVMODEW dm{};
    dm.dmSize = sizeof(dm);
    if (EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &dm) && dm.dmDisplayFrequency >= 48 && dm.dmDisplayFrequency <= 360) {
        frame_interval_ms_ = std::max<UINT>(6u, static_cast<UINT>(1000u / dm.dmDisplayFrequency));
    } else {
        frame_interval_ms_ = 8;
    }
    update_spring_targets(true);
    SetTimer(hwnd_, kNotchClockTimerId, 1000, nullptr);
    SetTimer(hwnd_, kNotchForegroundTimerId, 250, nullptr);
    if (!demo_mode_) {
        SetTimer(hwnd_, kNotchCaptureDetectTimerId, 200, nullptr);
    }
    if (pending_initial_reveal_) {
        SetTimer(hwnd_, kNotchRevealFallbackTimerId, 650, nullptr);
    }
    ensure_media_timer_state();
    render_frame();
    set_hit_region_for_state(expanded_);
    return true;
}

void NotchWindow::destroy() {
    if (hwnd_) {
        stop_anim_timer();
        if (media_timer_active_) {
            KillTimer(hwnd_, kNotchMediaTimerId);
            media_timer_active_ = false;
        }
        if (compact_hover_timer_active_) {
            KillTimer(hwnd_, kNotchCompactHoverTimerId);
            compact_hover_timer_active_ = false;
        }
        if (click_outside_timer_active_) {
            KillTimer(hwnd_, kNotchClickOutsideTimerId);
            click_outside_timer_active_ = false;
        }
        stop_queue_replay();
        cancel_auto_collapse();
        KillTimer(hwnd_, kNotchForegroundTimerId);
        KillTimer(hwnd_, kNotchClockTimerId);
        KillTimer(hwnd_, kNotchRevealFallbackTimerId);
        KillTimer(hwnd_, kNotchHudExpiryTimerId);
        set_optical_capture_timer(0);
        KillTimer(hwnd_, kNotchCaptureDetectTimerId);
        liquid_glass_.shutdown(hwnd_);
        last_optical_active_ = false;
    }
    smtc_monitor_.stop();
    lyrics_fetcher_.stop();
    shutdown_vsync_thread();
    detach_dcomp();
    if (ole_drop_target_) {
        ole_drop_target_->detach();
    }
    if (hwnd_ && ole_drop_registered_) {
        RevokeDragDrop(hwnd_);
        ole_drop_registered_ = false;
    }
    if (ole_drop_target_) {
        ole_drop_target_->Release();
        ole_drop_target_ = nullptr;
    }
    if (hwnd_) {
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
    }
}

bool NotchWindow::attach_dcomp() {
    if (!shared_ || !shared_->is_ready() || !hwnd_) return false;

    enable_notch_host_backdrop_dwm(hwnd_);
    os_backdrop_allowed_ = query_os_host_backdrop_allowed();

    auto desktop_interop = shared_->compositor().as<ABI::Windows::UI::Composition::Desktop::ICompositorDesktopInterop>();
    if (!desktop_interop) return false;

    ABI::Windows::UI::Composition::Desktop::IDesktopWindowTarget* raw_target = nullptr;
    if (FAILED(desktop_interop->CreateDesktopWindowTarget(hwnd_, FALSE, &raw_target)) || !raw_target) {
        return false;
    }
    target_ = wuc::Desktop::DesktopWindowTarget(raw_target, winrt::take_ownership_from_abi);

    root_visual_ = shared_->compositor().CreateContainerVisual();
    backdrop_visual_ = shared_->compositor().CreateSpriteVisual();
    content_visual_ = shared_->compositor().CreateSpriteVisual();

    root_visual_.Children().InsertAtTop(backdrop_visual_);
    root_visual_.Children().InsertAtTop(content_visual_);
    target_.Root(root_visual_);
    seen_device_gen_ = shared_->device_generation();
    return true;
}

void NotchWindow::detach_dcomp() {
    liquid_glass_.on_device_lost();
    last_optical_active_ = false;
    if (target_) target_.Root(nullptr);
    media_artwork_.clear();
    greeting_video_.clear();
    cached_fill_geo_dip_ = nullptr;
    cached_outline_geo_dip_ = nullptr;
    has_cached_geo_ = false;
    tab_prev_bmp_ = nullptr;
    tab_trans_valid_ = false;
    ID2D1DeviceContext* old_dc = offscreen_dc_.get();
    bool device_lost = (shared_ && shared_->device_generation() != seen_device_gen_);
    if (device_lost || !is_secondary_instance_) {
        notch_clear_text_format_cache();
        notch_clear_ai_chat_layout_cache();
        notch_clear_notif_banner_cache();
        notch_clear_media_queue_cache();
        notch_clear_app_logo_cache();
        notch_clear_lucide_icon_cache();
    } else if (old_dc) {
        notch_clear_text_brush_for_dc(old_dc);
        notch_clear_media_queue_cache_for_dc(old_dc);
        notch_clear_app_logo_cache_for_dc(old_dc);
    }
    offscreen_bmp_ = nullptr;
    offscreen_dc_ = nullptr;
    blur_brush_ = nullptr;
    surface_brush_ = nullptr;
    drawing_surface_ = nullptr;
    content_visual_ = nullptr;
    backdrop_visual_ = nullptr;
    root_visual_ = nullptr;
    target_ = nullptr;
    surface_px_w_ = 0;
    surface_px_h_ = 0;
}

void NotchWindow::apply_config(const NotchConfig& cfg) {
    bool pos_changed = (cfg_.position != cfg.position);
    if (cfg_.tab_size_preset != cfg.tab_size_preset) {
        tab_trans_valid_ = false;
    }
    cfg_ = cfg;
    if (pos_changed) {
        update_window_placement();
    }
    update_spring_targets(false);
    const bool geom_moving = is_geometry_animating();
    if (pos_changed || geom_moving) {
        set_hit_region_for_state(expanded_);
    }
    if (geom_moving) {
        start_anim_timer();
    }
    request_render();
}

void NotchWindow::emit_action(
    const std::string& action,
    const std::string& id,
    const std::string& extra,
    double value,
    bool flag,
    uint32_t pid,
    JsonValue payload
) {
    if (!action_cb_ || suppress_host_sync_) return;
    NotchActionEvent ev{};
    ev.action = action;
    ev.id = id;
    ev.extra = extra;
    ev.value = value;
    ev.flag = flag;
    ev.pid = pid;
    ev.payload = std::move(payload);
    action_cb_(ev);
}

void NotchWindow::sync_config_to_host() {
    if (!action_cb_ || suppress_host_sync_) return;
    emit_action("sync_store_section", "notch_config", "", 0.0, false, 0, export_notch_config_json(cfg_, settings_));
}

void NotchWindow::sync_store_section_to_host(const std::string& section) {
    if (!action_cb_ || suppress_host_sync_) return;
    if (section == "todos") {
        emit_action("sync_store_section", "todos", "", 0.0, false, 0, export_notch_todos_json(todo_));
    } else if (section == "pomodoro") {
        emit_action("sync_store_section", "pomodoro", "", 0.0, false, 0, export_notch_pomodoro_json(pomo_));
    } else if (section == "water") {
        emit_action("sync_store_section", "water", "", 0.0, false, 0, export_notch_water_json(water_));
    } else if (section == "notes") {
        emit_action("sync_store_section", "notes", "", 0.0, false, 0, export_notch_notes_json(notes_));
    } else if (section == "clipboard") {
        emit_action("sync_store_section", "clipboard", "", 0.0, false, 0, export_notch_clipboard_json(clip_));
    } else if (section == "shelf") {
        emit_action("sync_store_section", "shelf", "", 0.0, false, 0, export_notch_shelf_json(shelf_));
    } else if (section == "prayer") {
        emit_action("sync_store_section", "prayer", "", 0.0, false, 0, export_notch_prayer_json(prayer_));
    }
}

void NotchWindow::update_monitor(const MonitorDescriptor& mon) {
    mon_ = mon;
    dpr_ = std::max(1.0f, mon_.dpi_scale);
    liquid_glass_.on_monitor_changed(mon);
    if (hwnd_) {
        last_rgn_rect_ = RECT{};
        update_window_placement();
        set_hit_region_for_state(expanded_);
        render_frame();
    }
}

void NotchWindow::apply_notch_config_json(const JsonValue& payload) {
    if (!payload.is_object()) return;
    suppress_host_sync_ = true;
    const JsonValue* cfg_obj = payload.get("config");
    bool got_real_cfg = (cfg_obj && cfg_obj->is_object() && !cfg_obj->as_object().empty());
    bool is_initial_snap = false;
    if (got_real_cfg) {
        int prev_font_idx = settings_.font_size_idx;
        bool prev_follow_scale = settings_.follow_system_text_scale;
        float prev_sys_scale = settings_.system_text_scale;
        NotchConfig next_cfg = cfg_;
        if (parse_notch_config_json(*cfg_obj, next_cfg, settings_)) {
            if (settings_.font_size_idx != prev_font_idx
                || settings_.follow_system_text_scale != prev_follow_scale
                || std::abs(settings_.system_text_scale - prev_sys_scale) > 0.005f) {
                static constexpr float kFontScales[3] = { 0.92f, 1.0f, 1.09f };
                float sys_mult = settings_.follow_system_text_scale ? std::clamp(settings_.system_text_scale, 0.85f, 1.50f) : 1.0f;
                notch_set_global_font_scale(kFontScales[std::clamp(settings_.font_size_idx, 0, 2)] * sys_mult);
            }
            sysmon_.temp_fahrenheit = settings_.system_temp_fahrenheit;
            if (!settings_.media_enabled) {
                media_.has_media = false;
                media_.is_playing = false;
                idle_.media_playing = false;
            }
            if (!has_received_initial_config_) {
                cfg_ = next_cfg;
                has_received_initial_config_ = true;
                is_initial_snap = true;
                update_window_placement();
                update_spring_targets(true);
            } else {
                apply_config(next_cfg);
            }
        }
    }
    bool sync_stores = payload.get_bool("includeStores", is_initial_snap || !has_received_initial_config_);
    if (sync_stores) {
        if (const JsonValue* stores_obj = payload.get("stores"); stores_obj && stores_obj->is_object()) {
            bool prev_pomo_idle = (pomo_.is_running && pomo_.settings.show_idle_timer);
            apply_notch_stores_json(*stores_obj, todo_, pomo_, water_, notes_, clip_, shelf_, &prayer_);
            control_.stashed_files_count = static_cast<int>(shelf_.files.size());
            idle_.shelf_count = static_cast<int>(shelf_.files.size());
            bool next_pomo_idle = (pomo_.is_running && pomo_.settings.show_idle_timer);
            idle_.pomodoro_active = next_pomo_idle;
            if (next_pomo_idle != prev_pomo_idle && !is_initial_snap) {
                update_spring_targets(false);
                start_anim_timer();
            }
        }
    }
    refresh_tab_layout();
    suppress_host_sync_ = false;
    refresh_clock_if_needed();
    if (frame_state_.notif_active) frame_state_.title = tr("Notifikasi", "Notifications");
    else if (frame_state_.settings_active) frame_state_.title = tr("Pengaturan", "Settings");
    else frame_state_.title = notch_tab_title(frame_state_.current_tab_idx);
    set_hit_region_for_state(expanded_);
    if (is_initial_snap) {
        render_frame();
    } else {
        request_render();
    }
    if (is_initial_snap && pending_initial_reveal_ && hwnd_) {
        KillTimer(hwnd_, kNotchRevealFallbackTimerId);
        pending_initial_reveal_ = false;
        ShowWindow(hwnd_, SW_SHOWNOACTIVATE);
    }
}

void NotchWindow::apply_notch_data_json(const JsonValue& payload) {
    if (!payload.is_object()) return;
    bool prev_pomo_idle = (pomo_.is_running && pomo_.settings.show_idle_timer);
    std::string prev_pomo_text = idle_.pomodoro_text;
    bool prev_ai_streaming = ai_chat_.is_streaming;
    bool prev_ai_idle = idle_.ai_thinking;
    bool ai_only_payload = (payload.as_object().size() == 1 && payload.get("aiChat") != nullptr);
    gili::apply_notch_data_json(
        payload, control_, mixer_, notifs_, prayer_, sysmon_, idle_,
        &todo_, &pomo_, &water_, &notes_, &shelf_, &clip_, &ai_chat_
    );
    idle_.ai_thinking = ai_chat_.is_streaming;
    bool on_ai_tab_visible = (expanded_ && !frame_state_.notif_active && !frame_state_.settings_active &&
                              frame_state_.current_tab_idx == kNotchAiChatTabId);
    if (payload.get("aiChat") != nullptr) {
        if (on_ai_tab_visible) {
            ai_has_unread_reply_ = false;
            if (shared_) {
                float max_s = ai_chat_compute_max_scroll_y(shared_->dwrite_factory(), media_content_rect(), ai_chat_);
                if (ai_chat_.auto_follow_bottom) {
                    ai_chat_.scroll_target_y = max_s;
                } else {
                    ai_chat_.scroll_target_y = std::clamp(ai_chat_.scroll_target_y, 0.0f, max_s);
                    ai_chat_.scroll_y = std::clamp(ai_chat_.scroll_y, 0.0f, max_s);
                }
            }
            if (ai_chat_.is_streaming || std::abs(ai_chat_.scroll_target_y - ai_chat_.scroll_y) > 0.5f) {
                start_anim_timer();
            }
        } else if (prev_ai_streaming && !ai_chat_.is_streaming) {
            ai_has_unread_reply_ = true;
            if (!expanded_) {
                NotchIdleMode cur_im = resolve_idle_mode();
                bool urgent_overlay = (cur_im == NotchIdleMode::QuickTodo || cur_im == NotchIdleMode::QuickNote ||
                                       cur_im == NotchIdleMode::PrayerToast || cur_im == NotchIdleMode::WaterToast ||
                                       cur_im == NotchIdleMode::PomoCompleteAlert);
                if (!urgent_overlay) {
                    bool last_err = (!ai_chat_.messages.empty() && ai_chat_.messages.back().is_error);
                    show_idle_notif(
                        NotchIdleNotifKind::AiReady,
                        "",
                        last_err ? tr("AI Chat · Gagal", "AI Chat · Error") : tr("AI selesai menjawab", "AI reply ready"),
                        notch_ai_reply_toast_preview(ai_chat_),
                        false,
                        4800
                    );
                }
            }
        }
        if (prev_ai_idle != idle_.ai_thinking) {
            ensure_media_timer_state();
            if (!expanded_) {
                set_hit_region_for_state(false);
                update_spring_targets(false);
                start_anim_timer();
                render_frame();
            }
        }
        if (ai_only_payload && !on_ai_tab_visible) {
            return;
        }
    }
    if (const auto* lo = payload.get("lyricsOffset"); lo && lo->is_object()) {
        std::string t = lo->get_string("title", "");
        std::string a = lo->get_string("artist", "");
        if (!t.empty() && t == media_.title && a == media_.artist) {
            if (const auto* off = lo->get("offset"); off && off->is_number()) {
                media_.lyrics_offset_sec = std::clamp(off->as_number(), -5.0, 5.0);
            }
        }
    }
    frame_state_.unread_notifs = notif_unread_count(notifs_);
    idle_.unread_notif_count = frame_state_.unread_notifs;
    frame_state_.weather_temp = idle_.weather_temp;
    media_.volume_pct = control_.volume_pct;
    control_.stashed_files_count = static_cast<int>(shelf_.files.size());
    idle_.shelf_count = static_cast<int>(shelf_.files.size());
    idle_.pomodoro_active = pomo_.is_running && pomo_.settings.show_idle_timer;
    idle_.pomodoro_text = pomo_format_mmss(pomo_.remaining_sec);
    bool pomo_size_changed = !expanded_ && (prev_pomo_idle != idle_.pomodoro_active || (idle_.pomodoro_active && prev_pomo_text != idle_.pomodoro_text));
    if (pomo_size_changed) {
        update_spring_targets(false);
        set_hit_region_for_state(expanded_);
        start_anim_timer();
    }
    request_render();
}

void NotchWindow::apply_notch_toast_json(const JsonValue& payload) {
    if (!payload.is_object()) return;
    const std::string kind = payload.get_string("kind", "");
    uint32_t dur = static_cast<uint32_t>(std::max(800.0, payload.get_number("durationMs", 4200.0)));
    if (kind == "hud") {
        const std::string hk = payload.get_string("hudKind", "volume");
        NotchHudKind k = NotchHudKind::Volume;
        if (hk == "brightness") k = NotchHudKind::Brightness;
        else if (hk == "battery") k = NotchHudKind::Battery;
        int lvl = std::clamp(static_cast<int>(payload.get_number("level", 50.0)), 0, 100);
        bool muted = payload.get_bool("muted", false);
        std::string lbl = payload.get_string("label", hk == "brightness" ? tr("Kecerahan", "Brightness") : "Volume");
        trigger_hud(k, lvl, muted, lbl, static_cast<uint32_t>(std::max(1000.0, payload.get_number("durationMs", 2200.0))));
    } else if (kind == "greeting") {
        std::string title = payload.get_string("title", tr("Halo", "Hi"));
        std::string body = payload.get_string("body", tr("Selamat datang kembali!", "Welcome back!"));
        bool is_night = payload.get_bool("isNight", false);
        show_idle_notif(NotchIdleNotifKind::Greeting, "", title, body, false, std::max<uint32_t>(dur, 6000u), is_night);
    } else if (kind == "notif") {
        std::string notif_id = payload.get_string("notifId", "");
        std::string app = payload.get_string("appName", "Windows");
        std::string aumid = payload.get_string("aumid", "");
        uint32_t win_id = static_cast<uint32_t>(std::max(0.0, payload.get_number("windowsId", 0.0)));
        std::string title = payload.get_string("title", "");
        std::string body = payload.get_string("body", "");
        bool compact = payload.get_bool("compactPill", false);
        const std::string nkind = payload.get_string("notifKind", "message");
        NotchIdleNotifKind nk = NotchIdleNotifKind::Message;
        if (nkind == "clipboard") nk = NotchIdleNotifKind::Clipboard;
        else if (nkind == "system") nk = NotchIdleNotifKind::System;
        show_idle_notif(nk, app, title, body, compact, dur, false, notif_id, aumid, win_id);
    } else if (kind == "water") {
        const std::string wk = payload.get_string("waterKind", "drink");
        NotchWaterToastKind k = NotchWaterToastKind::TimeToDrink;
        if (wk == "logged") k = NotchWaterToastKind::Logged;
        else if (wk == "threat") k = NotchWaterToastKind::StreakThreatened;
        else if (wk == "streak") k = NotchWaterToastKind::StreakIncreased;
        int ml = static_cast<int>(payload.get_number("loggedMl", 250.0));
        show_water_toast(k, ml, dur);
    } else if (kind == "prayer") {
        bool is_time = payload.get_bool("isPrayerTime", true);
        int idx = std::clamp(static_cast<int>(payload.get_number("prayerIndex", 0.0)), 0, 4);
        int mins = static_cast<int>(payload.get_number("minutesLeft", 0.0));
        show_prayer_toast(is_time, idx, mins, dur);
    }
}

void NotchWindow::apply_notch_cmd_json(const JsonValue& payload) {
    if (!payload.is_object()) return;
    const std::string cmd = payload.get_string("cmd", "");
    if (cmd == "expand") {
        apply_default_open_tab();
        set_expanded(true);
    } else if (cmd == "collapse") {
        set_expanded(false);
    } else if (cmd == "toggle") {
        set_expanded(!expanded_);
    } else if (cmd == "set_tab") {
        int tab = static_cast<int>(payload.get_number("tab", 0.0));
        set_active_tab(tab);
        if (payload.get_bool("expand", true)) set_expanded(true);
    } else if (cmd == "open_quick_todo") {
        open_quick_capture(NotchQuickCaptureKind::QuickTodo, payload.get_string("shortcut", ""));
    } else if (cmd == "open_quick_note") {
        open_quick_capture(NotchQuickCaptureKind::QuickNote, payload.get_string("shortcut", ""));
    } else if (cmd == "close_quick_capture") {
        close_quick_capture();
    } else if (cmd == "open_notifications") {
        frame_state_.settings_active = false;
        frame_state_.notif_active = true;
        frame_state_.title = tr("Notifikasi", "Notifications");
        sync_frame_visibility();
        set_expanded(true);
    } else if (cmd == "open_settings") {
        frame_state_.notif_active = false;
        frame_state_.settings_active = true;
        frame_state_.title = tr("Pengaturan", "Settings");
        sync_frame_visibility();
        set_expanded(true);
    } else if (cmd == "toggle_visibility") {
        if (hwnd_) {
            bool vis = IsWindowVisible(hwnd_) != FALSE;
            if (vis) {
                set_expanded(false);
                reset_pointer_drag_state();
                ShowWindow(hwnd_, SW_HIDE);
            } else {
                ShowWindow(hwnd_, SW_SHOWNOACTIVATE);
                render_frame();
            }
        }
    } else if (cmd == "set_compact") {
        bool c = payload.get_bool("compact", false);
        bool prev_active = is_auto_compact_active();
        host_compact_override_ = c;
        if (is_auto_compact_active() != prev_active && !expanded_) {
            update_spring_targets(false);
            set_hit_region_for_state(false);
            ensure_media_timer_state();
            start_anim_timer();
        }
    } else if (cmd == "set_miniplayer_open") {
        bool open = payload.get_bool("open", false);
        if (media_.miniplayer_open != open) {
            media_.miniplayer_open = open;
            if (!open) {
                idle_ov_inter_.prev_lyric_line_idx = -1;
                idle_ov_inter_.last_lyric_line_idx = -1;
                idle_ov_inter_.lyric_fade_t = 1.0f;
                idle_ov_inter_.idle_lyric_scroll_init = false;
                idle_ov_inter_.lyric_marquee_sec = 0.0f;
            }
            ensure_media_timer_state();
            if (!expanded_) {
                update_spring_targets(false);
                set_hit_region_for_state(false);
                start_anim_timer();
            }
            request_render();
        }
    } else if (cmd == "add_shelf_item") {
        if (const auto* item = payload.get("item"); item && item->is_object()) {
            NotchShelfFile sf{};
            sf.id = shelf_.next_id++;
            sf.name = item->get_string("name", "File");
            sf.path = item->get_string("path", "");
            sf.ext = item->get_string("ext", "");
            sf.size_formatted = item->get_string("sizeFormatted", "");
            sf.from_phone = item->get_bool("fromPhone", true);
            sf.is_new = true;
            if (!sf.name.empty()) {
                shelf_.files.insert(shelf_.files.begin(), std::move(sf));
                if (shelf_.files.size() > 24) shelf_.files.resize(24);
                control_.stashed_files_count = static_cast<int>(shelf_.files.size());
                idle_.shelf_count = static_cast<int>(shelf_.files.size());
                render_frame();
            }
        }
    }
}

void NotchWindow::apply_audio_spectrum(const AudioSpectrumState& spec) {
    if (!spec.has_live_data) return;
    for (size_t i = 0; i < 16; ++i) {
        idle_.spectrum[i] = spec.bands[i];
    }
    if (spec.is_playing && !media_timer_active_ &&
        (expanded_ || resolve_idle_mode() == NotchIdleMode::MediaIdle)) {
        request_render();
    }
}

void NotchWindow::apply_telemetry(const SystemTrayTelemetry& tel) {
    bool changed = false;
    if (tel.battery_present && (idle_.battery_percent != tel.battery_percent || idle_.battery_charging != tel.battery_charging)) {
        idle_.battery_percent = tel.battery_percent;
        idle_.battery_charging = tel.battery_charging;
        changed = true;
    }
    int vol_pct = std::clamp(static_cast<int>(std::round(tel.volume * 100.0f)), 0, 100);
    if (!media_inter_.is_dragging_volume && !control_inter_.dragging_volume && !mixer_inter_.dragging_master) {
        if (control_.volume_pct != vol_pct) {
            control_.volume_pct = vol_pct;
            media_.volume_pct = vol_pct;
            mixer_.master_volume_pct = vol_pct;
            changed = true;
        }
        if (mixer_.master_muted != tel.muted) {
            mixer_.master_muted = tel.muted;
            changed = true;
        }
    }
    if (control_.wifi_connected != tel.wifi_connected) {
        control_.wifi_connected = tel.wifi_connected;
        changed = true;
    }
    if (changed) {
        request_render();
    }
}

void NotchWindow::apply_idle_state(const NotchIdleState& state) {
    idle_ = state;
    update_spring_targets(false);
    if (!expanded_) {
        set_hit_region_for_state(false);
    }
    start_anim_timer();
    render_frame();
}

void NotchWindow::trigger_hud(NotchHudKind kind, int level, bool muted, const std::string& label, uint32_t duration_ms) {
    uint64_t now = GetTickCount64();
    bool was_same_hud = (hud_.kind == kind && now < hud_.active_until_ms);
    hud_.kind = kind;
    hud_.level = std::clamp(level, 0, 100);
    hud_.muted = muted;
    hud_.label = label;
    hud_.active_until_ms = now + duration_ms;
    if (kind == NotchHudKind::Volume) {
        media_.volume_pct = hud_.level;
        control_.volume_pct = hud_.level;
        mixer_.master_volume_pct = hud_.level;
        mixer_.master_muted = hud_.muted;
    } else if (kind == NotchHudKind::Brightness) {
        control_.brightness_pct = hud_.level;
    }
    if (!was_same_hud) {
        hud_.display_level = muted ? 0.0f : static_cast<float>(hud_.level);
        if (!expanded_) {
            set_hit_region_for_state(false);
        }
        update_spring_targets(false);
    }
    if (hwnd_) {
        SetTimer(hwnd_, kNotchHudExpiryTimerId, duration_ms + 30u, nullptr);
    }
    // Coalesce HUD updates onto the VSync animation loop (zero per-tick SetWindowRgn stalls or out-of-phase commits)
    render_pending_ = true;
    start_anim_timer();
}

void NotchWindow::apply_default_open_tab() {
    if (frame_state_.notif_active || frame_state_.settings_active) return;
    const auto& order = frame_state_.tab_order;
    constexpr uint64_t kTabIdleResetMs = 5 * 60 * 1000;
    bool idle_expired = collapsed_at_ms_ > 0 && GetTickCount64() - collapsed_at_ms_ > kTabIdleResetMs;
    bool media_ready = media_.has_media && media_.is_playing && notch_tab_position(order, 0) >= 0;
    bool ai_priority = (ai_chat_.is_streaming || ai_has_unread_reply_) && notch_tab_position(order, kNotchAiChatTabId) >= 0;

    int target = frame_state_.current_tab_idx;
    if (ai_priority) target = kNotchAiChatTabId;
    else if (idle_expired) target = media_ready ? 0 : (notch_tab_position(order, 1) >= 0 ? 1 : order.front());
    else if (!cfg_.prevent_auto_open_media && media_ready) target = 0;
    else if (cfg_.default_open_behavior == "first_tab") target = order.front();
    else if (cfg_.default_open_behavior == "quick_control") target = notch_tab_position(order, 1) >= 0 ? 1 : order.front();

    if (target != frame_state_.current_tab_idx) set_active_tab(target);
}

int NotchWindow::neighbor_tab(int step) const {
    const auto& order = frame_state_.tab_order;
    int active_id = frame_state_.notif_active ? kNotchNotifTabId : frame_state_.current_tab_idx;
    int pos = notch_tab_position(order, active_id);
    if (pos < 0 || order.empty()) return frame_state_.current_tab_idx;
    int next_pos = std::clamp(pos + step, 0, static_cast<int>(order.size()) - 1);
    return order[next_pos];
}

void NotchWindow::refresh_tab_layout() {
    std::vector<int> order = cfg_.tab_order.empty() ? notch_default_tab_order() : cfg_.tab_order;
    frame_state_.tab_order = order;
    frame_state_.total_tabs = static_cast<int>(order.size());
    frame_state_.show_settings_button = cfg_.settings_in_dock;
    sync_frame_visibility();
    // emit_action() is muted while a host config sync is applied, so adzan stop must bypass that guard
    auto stop_adzan_now = [this]() {
        const bool prev_suppress = suppress_host_sync_;
        suppress_host_sync_ = false;
        emit_action("stop_adzan");
        suppress_host_sync_ = prev_suppress;
    };
    if (!demo_mode_ && notch_tab_position(order, 10) < 0) {
        if (prayer_.audio_preview_playing) {
            prayer_.audio_preview_playing = false;
            stop_adzan_now();
        }
        if (prayer_toast_.active) {
            if (prayer_toast_.is_prayer_time) stop_adzan_now();
            prayer_toast_.active = false;
            if (!expanded_) {
                set_hit_region_for_state(false);
                update_spring_targets(false);
                start_anim_timer();
            }
        }
    }
    if (!frame_state_.notif_active && !frame_state_.settings_active &&
        notch_tab_position(order, frame_state_.current_tab_idx) < 0) {
        set_active_tab(order.front());
        return;
    }
    if (!frame_state_.notif_active && !frame_state_.settings_active) set_active_tab_flags_only();
}

void NotchWindow::set_active_tab_flags_only() {
    int pos = notch_tab_position(frame_state_.tab_order, frame_state_.current_tab_idx);
    frame_state_.has_prev = pos > 0;
    frame_state_.has_next = pos >= 0 && pos < static_cast<int>(frame_state_.tab_order.size()) - 1;
}

void NotchWindow::set_active_tab(int tab_idx) {
    if (tab_idx == kNotchNotifTabId) {
        if (!frame_state_.notif_active) {
            capture_tab_transition_snapshot(1.0f);
            frame_state_.settings_active = false;
            frame_state_.notif_active = true;
            frame_state_.title = tr("Notifikasi", "Notifications");
            notifs_.dnd_active = (control_.focus_mode == NotchFocusMode::Dnd);
            int npos = notch_tab_position(frame_state_.tab_order, kNotchNotifTabId);
            frame_state_.has_prev = npos > 0;
            frame_state_.has_next = npos >= 0 && npos < static_cast<int>(frame_state_.tab_order.size()) - 1;
            emit_action("request_notch_data", "notifications");
            sync_frame_visibility();
            set_hit_region_for_state(true);
            update_spring_targets(false);
            start_anim_timer();
            request_render();
        }
        return;
    }
    int prev = frame_state_.current_tab_idx;
    bool was_notif = frame_state_.notif_active;
    bool was_settings = frame_state_.settings_active;
    bool had_tall_view = was_notif
        || (prev == 1 && control_.active_submenu != NotchControlSubmenu::None)
        || (prev == kNotchAiChatTabId && ai_chat_.tall_expanded);
    int clamped = std::clamp(tab_idx, 0, kNotchTabCount - 1);
    const auto& order = frame_state_.tab_order;
    if (notch_tab_position(order, clamped) < 0) {
        clamped = notch_tab_position(order, prev) >= 0 ? prev : order.front();
    }
    int prev_pos = notch_tab_position(order, prev);
    int new_pos = notch_tab_position(order, clamped);

    float trans_dir = 0.0f;
    if (was_notif) trans_dir = 1.0f;
    else if (was_settings) trans_dir = -1.0f;
    else if (clamped != prev) trans_dir = (new_pos > prev_pos) ? 1.0f : -1.0f;
    if (trans_dir != 0.0f) {
        capture_tab_transition_snapshot(trans_dir);
    }

    frame_state_.notif_active = false;
    frame_state_.settings_active = false;
    frame_state_.current_tab_idx = clamped;
    set_active_tab_flags_only();
    frame_state_.title = notch_tab_title(clamped);
    frame_state_.unread_notifs = notif_unread_count(notifs_);
    control_.volume_pct = media_.volume_pct;
    control_.stashed_files_count = static_cast<int>(shelf_.files.size());
    mixer_.master_volume_pct = media_.volume_pct;
    control_.active_submenu = NotchControlSubmenu::None;
    control_.mode_dropdown_open = false;
    control_.power_menu_open = false;
    control_.pending_power = NotchPendingPower::None;
    todo_.composer_open = false;
    if (clamped != prev || was_notif || was_settings) {
        ai_chat_.tall_expanded = false;
    }
    if (clamped == 1) {
        emit_action("request_notch_data", "control");
    } else if (clamped == 6) {
        emit_action("request_notch_data", "mixer");
    } else if (clamped == kNotchAiChatTabId) {
        ai_has_unread_reply_ = false;
        emit_action("request_notch_data", "ai_chat");
        if (ai_chat_.auto_follow_bottom && shared_) {
            float max_s = ai_chat_compute_max_scroll_y(shared_->dwrite_factory(), ai_chat_expanded_content_rect(), ai_chat_);
            ai_chat_.scroll_y = max_s;
            ai_chat_.scroll_target_y = max_s;
        }
    }
    todo_.armed_delete_id = -1;
    pomo_.task_dropdown_open = false;
    pomo_.show_settings = false;
    shelf_.show_settings = false;
    if (shelf_.transfer_mode != NotchShelfTransferMode::Idle) {
        clear_shelf_transfer_state();
        emit_action("stop_shelf_transfer");
    }
    mixer_.show_output_view = false;
    notes_.editing_note_id = -1;
    notes_.focused_field = NotchNoteEditField::None;
    notes_.focused_check_idx = -1;
    clip_.search_focused = false;
    water_.sub_view = NotchWaterSubView::Capsule;
    water_.confirm_reset = false;
    prayer_.sub_view = NotchPrayerSubView::Main;
    prayer_.search_focused = false;
    prayer_.audio_preview_playing = false;
    ai_chat_.input_focused = false;
    ai_chat_.input_all_selected = false;
    ai_chat_.model_dropdown_open = false;
    ai_chat_.history_open = false;
    release_notch_text_input_if_unfocused();
    sync_frame_visibility();
    if (!tab_trans_valid_ && clamped != prev) {
        anim_tab_slide_.snap((new_pos > prev_pos) ? 28.0f : -28.0f);
        anim_tab_slide_.target = 0.0f;
    }
    if ((had_tall_view || (clamped == kNotchAiChatTabId && ai_chat_.tall_expanded)) && expanded_) {
        set_hit_region_for_state(true);
    }
    update_spring_targets(false);
    start_anim_timer();
    request_render();
}

void NotchWindow::sync_frame_visibility() {
    bool editing_note = (!frame_state_.notif_active && !frame_state_.settings_active && frame_state_.current_tab_idx == 7 && notes_.editing_note_id >= 0);
    bool prayer_custom_header = (!frame_state_.notif_active && !frame_state_.settings_active && frame_state_.current_tab_idx == 10);
    frame_state_.hide_title_bar = editing_note || prayer_custom_header;
    frame_state_.hide_page_dots = editing_note || !cfg_.show_page_dots;
}

bool NotchWindow::is_tab_swipe_disabled() const {
    if (frame_state_.notif_active || frame_state_.settings_active) return true;
    if (frame_state_.current_tab_idx == 1 && (control_.active_submenu != NotchControlSubmenu::None || control_.mode_dropdown_open || control_.power_menu_open)) return true;
    if (frame_state_.current_tab_idx == 2 && (todo_.calendar.open || todo_.composer_open || todo_.editing_task_id >= 0)) return true;
    if (frame_state_.current_tab_idx == 3 && (pomo_.show_settings || pomo_.task_dropdown_open)) return true;
    if (frame_state_.current_tab_idx == 4 && (shelf_.show_settings || shelf_.transfer_mode != NotchShelfTransferMode::Idle)) return true;
    if (frame_state_.current_tab_idx == 6 && mixer_.show_output_view) return true;
    if (frame_state_.current_tab_idx == 7 && notes_.editing_note_id >= 0) return true;
    if (frame_state_.current_tab_idx == 9 && water_.sub_view != NotchWaterSubView::Capsule) return true;
    if (frame_state_.current_tab_idx == 10 && prayer_.sub_view != NotchPrayerSubView::Main) return true;
    if (frame_state_.current_tab_idx == kNotchAiChatTabId && (ai_chat_.model_dropdown_open || ai_chat_.history_open || ai_chat_.input_focused)) return true;
    return false;
}

bool NotchWindow::is_auto_close_blocked() const {
    if (drag_over_ || is_shelf_dragging_out_ || file_dialog_open_) return true;
    if (settings_.close_delay_idx == 3) return true; // Manual mode (-1)
    if (pan_active_ || media_inter_.is_seeking || media_inter_.is_dragging_volume ||
        control_inter_.dragging_brightness || control_inter_.dragging_volume ||
        mixer_inter_.dragging_master || mixer_inter_.dragging_output_slider || mixer_inter_.dragging_app_index >= 0 ||
        notes_inter_.dragging_row || shelf_inter_.dragging_row ||
        prayer_inter_.dragging_volume || settings_inter_.dragging != NotchSettingsSlider::None) {
        return true;
    }
    // Never auto-collapse while user is actively typing in any visible input field (1:1 App.tsx:2182-2188)
    const bool tab_visible = !frame_state_.notif_active && !frame_state_.settings_active;
    if (tab_visible && frame_state_.current_tab_idx == 2 && (todo_.composer_open || todo_.editing_task_id >= 0)) return true;
    if (tab_visible && frame_state_.current_tab_idx == 7 && notes_.focused_field != NotchNoteEditField::None) return true;
    if (tab_visible && frame_state_.current_tab_idx == 8 && clip_.search_focused) return true;
    if (tab_visible && frame_state_.current_tab_idx == 10 && prayer_.search_focused) return true;
    if (tab_visible &&
        frame_state_.current_tab_idx == kNotchAiChatTabId &&
        (ai_chat_.input_focused || ai_chat_.model_dropdown_open || ai_chat_.history_open)) return true;
    if (frame_state_.settings_active &&
        (settings_.weather_search_focused || settings_.surface_picker.hex_focused || settings_.text_picker.hex_focused)) return true;
    return false;
}

void NotchWindow::cancel_auto_collapse() {
    if (collapse_timer_active_ && hwnd_) {
        KillTimer(hwnd_, kNotchCollapseTimerId);
    }
    collapse_timer_active_ = false;
}

void NotchWindow::schedule_auto_collapse() {
    if (!expanded_ || !hwnd_ || is_auto_close_blocked()) return;
    UINT delay_ms = 1000;
    if (settings_.close_delay_idx == 0) delay_ms = 120;      // Instant (with 120ms debounce buffer like App.tsx:2165)
    else if (settings_.close_delay_idx == 1) delay_ms = 1000; // 1s
    else if (settings_.close_delay_idx == 2) delay_ms = 3000; // 3s
    else return;                                              // Manual
    SetTimer(hwnd_, kNotchCollapseTimerId, delay_ms, nullptr);
    collapse_timer_active_ = true;
}

void NotchWindow::set_control_preview_overlay(const std::string& kind) {
    if (kind == "wifi") control_.active_submenu = NotchControlSubmenu::Wifi;
    else if (kind == "bt") control_.active_submenu = NotchControlSubmenu::Bluetooth;
    else if (kind == "mode") control_.mode_dropdown_open = true;
    else if (kind == "power") control_.power_menu_open = true;
    else if (kind == "todo_cal") todo_open_calendar_for_task(todo_, 1);
    else if (kind == "pomo_settings") pomo_.show_settings = true;
    else if (kind == "pomo_tasks") pomo_.task_dropdown_open = true;
    else if (kind == "shelf_empty") shelf_.files.clear();
    else if (kind == "shelf_settings") shelf_.show_settings = true;
    else if (kind == "shelf_send") shelf_.transfer_mode = NotchShelfTransferMode::Send;
    else if (kind == "sys_cpu") sysmon_.sub_tab = NotchSysSubTab::Cpu;
    else if (kind == "sys_gpu") sysmon_.sub_tab = NotchSysSubTab::Gpu;
    else if (kind == "sys_wifi") sysmon_.sub_tab = NotchSysSubTab::Wifi;
    else if (kind == "sys_mem") sysmon_.sub_tab = NotchSysSubTab::Memory;
    else if (kind == "audio_output") mixer_.show_output_view = true;
    else if (kind == "notif") {
        frame_state_.notif_active = true;
        frame_state_.title = tr("Notifikasi", "Notifications");
        update_spring_targets(true);
        render_frame();
        return;
    }
    else if (kind == "notif_empty") {
        frame_state_.notif_active = true;
        frame_state_.title = tr("Notifikasi", "Notifications");
        notifs_.items.clear();
        frame_state_.unread_notifs = 0;
        update_spring_targets(true);
        render_frame();
        return;
    }
    else if (kind == "note_editor") { notes_.editing_note_id = 1; sync_frame_visibility(); }
    else if (kind == "clip_empty") { clip_.items.clear(); }
    else if (kind == "water_streak") { water_.sub_view = NotchWaterSubView::Streak; }
    else if (kind == "water_history") { water_.sub_view = NotchWaterSubView::History; water_.history_show_logs = false; }
    else if (kind == "water_history_logs") { water_.sub_view = NotchWaterSubView::History; water_.history_show_logs = true; }
    else if (kind == "water_settings") { water_.sub_view = NotchWaterSubView::Settings; }
    else if (kind == "prayer_reminders") { prayer_.sub_view = NotchPrayerSubView::Reminders; }
    else if (kind == "prayer_location") { prayer_.sub_view = NotchPrayerSubView::Location; }
    else if (kind == "nav_open") {
        frame_state_.bottom_nav_hovered = true;
        frame_state_.bottom_nav_morph = 1.0f;
        anim_bottom_nav_.snap(1.0f);
    } else if (kind == "compact") {
        expanded_ = false;
        settings_.auto_compact = true;
        auto_compact_triggered_ = true;
        update_spring_targets(true);
        render_frame();
        return;
    } else if (kind == "idle_standard") {
        expanded_ = false;
        media_.is_playing = false;
        pomo_.is_running = false;
        auto_compact_triggered_ = false;
        update_spring_targets(true);
        render_frame();
        return;
    } else if (kind == "idle_lyrics") {
        expanded_ = false;
        media_.has_media = true;
        media_.is_playing = true;
        media_.show_lyrics = true;
        media_.position_sec = 4.6;
        auto_compact_triggered_ = false;
        update_spring_targets(true);
        render_frame();
        return;
    } else if (kind == "idle_media") {
        expanded_ = false;
        media_.has_media = true;
        media_.is_playing = true;
        media_.show_lyrics = false;
        auto_compact_triggered_ = false;
        update_spring_targets(true);
        render_frame();
        return;
    } else if (kind == "idle_pomo") {
        expanded_ = false;
        pomo_.is_running = true;
        pomo_.settings.show_idle_timer = true;
        pomo_.remaining_sec = 18 * 60 + 42;
        pomo_.total_sec = 25 * 60;
        auto_compact_triggered_ = false;
        update_spring_targets(true);
        render_frame();
        return;
    } else if (kind == "idle_pomo_alert") {
        expanded_ = false;
        pomo_alert_ = NotchPomoAlertState{ true, true, 5, 2, 4, 50, "Polish Gili Native Notch" };
        update_spring_targets(true);
        render_frame();
        return;
    } else if (kind == "idle_hud_vol") {
        expanded_ = false;
        hud_ = NotchHudState{ NotchHudKind::Volume, 72, false, "Volume", GetTickCount64() + 60000, 72.0f };
        update_spring_targets(true);
        render_frame();
        return;
    } else if (kind == "idle_hud_bri") {
        expanded_ = false;
        hud_ = NotchHudState{ NotchHudKind::Brightness, 85, false, tr("Kecerahan", "Brightness"), GetTickCount64() + 60000, 85.0f };
        update_spring_targets(true);
        render_frame();
        return;
    } else if (kind == "idle_greeting_compact") {
        expanded_ = false;
        show_idle_notif(NotchIdleNotifKind::Greeting, "", tr("Halo, Faiz", "Hi, Faiz"), tr("Selamat Sore!", "Good Afternoon!"), false, 60000, false);
        idle_notif_.created_ms = GetTickCount64() - 1200; // mid-animation frame of Gili logo video
        idle_notif_.greeting_expanded = false;
        idle_notif_.greeting_expand_t = 0.0f;
        update_spring_targets(true);
        render_frame();
        return;
    } else if (kind == "idle_greeting") {
        expanded_ = false;
        show_idle_notif(NotchIdleNotifKind::Greeting, "", tr("Halo, Faiz", "Hi, Faiz"), tr("Selamat Sore!", "Good Afternoon!"), false, 60000, false);
        idle_notif_.created_ms = GetTickCount64() - 1200; // crisp Gili logo video frame
        idle_notif_.greeting_expanded = true;
        idle_notif_.greeting_expand_t = 1.0f;
        update_spring_targets(true);
        render_frame();
        return;
    } else if (kind == "idle_notif_wa") {
        expanded_ = false;
        show_idle_notif(NotchIdleNotifKind::Message, "WhatsApp", "Budi Santoso", "Gas review build native C++ sore ini!", false, 60000, false);
        update_spring_targets(true);
        render_frame();
        return;
    } else if (kind == "idle_notif_clip") {
        expanded_ = false;
        show_idle_notif(NotchIdleNotifKind::Clipboard, "", tr("Disalin ke Papan Klip", "Copied to Clipboard"), tr("Teks", "Text"), true, 60000, false);
        update_spring_targets(true);
        render_frame();
        return;
    } else if (kind == "idle_water_drink") {
        expanded_ = false;
        show_water_toast(NotchWaterToastKind::TimeToDrink, 250, 60000);
        update_spring_targets(true);
        render_frame();
        return;
    } else if (kind == "idle_water_logged") {
        expanded_ = false;
        show_water_toast(NotchWaterToastKind::Logged, 250, 60000);
        update_spring_targets(true);
        render_frame();
        return;
    } else if (kind == "idle_water_threat") {
        expanded_ = false;
        show_water_toast(NotchWaterToastKind::StreakThreatened, 250, 60000);
        update_spring_targets(true);
        render_frame();
        return;
    } else if (kind == "idle_water_streak") {
        expanded_ = false;
        show_water_toast(NotchWaterToastKind::StreakIncreased, 250, 60000);
        update_spring_targets(true);
        render_frame();
        return;
    } else if (kind == "idle_prayer_pre") {
        expanded_ = false;
        show_prayer_toast(false, 1, 5, 60000);
        update_spring_targets(true);
        render_frame();
        return;
    } else if (kind == "idle_prayer_adzan") {
        expanded_ = false;
        show_prayer_toast(true, 1, 0, 60000);
        update_spring_targets(true);
        render_frame();
        return;
    } else if (kind == "media_dropdown") {
        expanded_ = true;
        frame_state_.current_tab_idx = 0;
        frame_state_.notif_active = false;
        frame_state_.settings_active = false;
        media_.show_lyrics = true;
        media_.provider_dropdown_open = true;
        sync_frame_visibility();
        update_spring_targets(true);
        render_frame();
        return;
    } else if (kind == "media_queue") {
        expanded_ = true;
        frame_state_.current_tab_idx = 0;
        frame_state_.notif_active = false;
        frame_state_.settings_active = false;
        media_.show_lyrics = false;
        sync_frame_visibility();
        update_spring_targets(true);
        render_frame();
        return;
    } else if (kind == "media_queue_empty") {
        expanded_ = true;
        frame_state_.current_tab_idx = 0;
        frame_state_.notif_active = false;
        frame_state_.settings_active = false;
        media_.show_lyrics = false;
        media_.queue_history.clear();
        sync_frame_visibility();
        update_spring_targets(true);
        render_frame();
        return;
    }
    else if (kind == "settings" || kind == "settings_scrolled" || kind == "settings_colors" || kind == "settings_behavior") {
        frame_state_.notif_active = false;
        frame_state_.settings_active = true;
        frame_state_.title = tr("Pengaturan", "Settings");
        frame_state_.has_prev = true;
        frame_state_.has_next = false;
        if (kind == "settings_colors") {
            cfg_.custom_color_enabled = true;
            cfg_.custom_color = "#1d4ed8";
            settings_.scroll_y = 850.0f;
        } else if (kind == "settings_behavior") {
            settings_.weather_expanded = true;
            settings_.weather_search_query = "ba";
            settings_.scroll_y = 1095.0f;
        } else {
            settings_.scroll_y = (kind == "settings_scrolled") ? 360.0f : 0.0f;
        }
        settings_.scroll_target_y = settings_.scroll_y;
        sync_frame_visibility();
    }
    update_spring_targets(false);
    start_anim_timer();
    render_frame();
}

void NotchWindow::dispatch_smtc_control(SmtcControlKind kind, double seek_sec) {
    if (live_media_enabled_) {
        smtc_monitor_.send_control(kind, seek_sec);
    } else if (media_control_cb_) {
        media_control_cb_(kind, seek_sec);
    }
}

void NotchWindow::send_media_control(SmtcControlKind kind, double seek_sec) {
    if (live_media_enabled_) {
        smtc_monitor_.send_control(kind, seek_sec);
    }
}

void NotchWindow::request_lyrics_refresh(const std::string& provider, bool force_refresh) {
    if (!live_media_enabled_ || !media_.has_media) return;
    media_.selected_lyrics_provider = provider;
    media_.lyrics.clear();
    media_.lyrics_loading = true;
    media_.lyrics_instrumental = false;
    media_.active_lyrics_provider_id.clear();
    lyrics_fetcher_.request_lyrics(media_.title, media_.artist, media_.duration_sec, provider, force_refresh);
    if (media_update_cb_) media_update_cb_(media_);
    render_frame();
}

void NotchWindow::apply_external_media(const NotchMediaState& incoming) {
    if (live_media_enabled_) return;
    if (!settings_.media_enabled) {
        media_.has_media = false;
        media_.is_playing = false;
        idle_.media_playing = false;
        return;
    }
    bool track_changed = (incoming.title != media_.title || incoming.artist != media_.artist);
    bool lyrics_changed = (incoming.lyrics.size() != media_.lyrics.size()
        || incoming.lyrics_synced != media_.lyrics_synced
        || incoming.lyrics_loading != media_.lyrics_loading);
    bool was_playing = media_.is_playing;
    bool had_media = media_.has_media;
    bool keep_lyrics_view = media_.show_lyrics;
    bool keep_provider_dd = media_.provider_dropdown_open;
    double keep_pos = media_.position_sec;
    int keep_vol = media_.volume_pct;
    media_ = incoming;
    media_.show_lyrics = keep_lyrics_view;
    media_.provider_dropdown_open = keep_provider_dd;
    if (media_inter_.is_seeking) {
        media_.position_sec = keep_pos;
    }
    if (media_inter_.is_dragging_volume) {
        media_.volume_pct = keep_vol;
    }
    if (track_changed || lyrics_changed) {
        media_inter_.scroll_initialized = false;
        media_inter_.prev_active_lyric_idx = -1;
        media_inter_.curr_active_lyric_idx = -1;
        media_inter_.lyric_line_trans_t = 1.0f;
        media_inter_.plain_lyrics_scroll_y = 0.0f;
        idle_ov_inter_.prev_lyric_line_idx = -1;
        idle_ov_inter_.last_lyric_line_idx = -1;
        idle_ov_inter_.lyric_fade_t = 1.0f;
        idle_ov_inter_.idle_lyric_scroll_init = false;
        idle_ov_inter_.lyric_marquee_sec = 0.0f;
    }
    if (!media_.has_media) {
        media_artwork_.clear();
    }
    idle_.media_playing = media_.has_media && media_.is_playing;
    idle_.media_title = media_.title;
    idle_.media_artist = media_.artist;
    if (!expanded_ && (was_playing != media_.is_playing || had_media != media_.has_media || track_changed || lyrics_changed)) {
        update_spring_targets(false);
        set_hit_region_for_state(false);
        start_anim_timer();
    }
    ensure_media_timer_state();
    render_frame();
}

void NotchWindow::start_live_media() {
    if (!hwnd_ || live_media_enabled_) return;
    live_media_enabled_ = true;
    // Clear demo placeholder so Idle & Media Tab reflect real Windows SMTC immediately
    media_.has_media = false;
    media_.is_playing = false;
    media_.title.clear();
    media_.artist.clear();
    media_.album.clear();
    media_.album_art_path.clear();
    media_.duration_sec = 0.0;
    media_.position_sec = 0.0;
    media_.lyrics.clear();
    media_.queue_titles.clear();
    media_.queue_history.clear();
    media_.replaying_history_index = -1;
    session_timeline_.clear();
    timeline_pos_ = -1;
    stop_queue_replay();
    media_.lyrics_synced = true;
    media_.lyrics_loading = false;
    media_.lyrics_instrumental = false;
    media_.lyrics_offset_sec = 0.0;
    media_.active_lyrics_provider_id.clear();
    media_.provider_dropdown_open = false;
    media_.lyrics_provider = tr("Otomatis", "Auto");
    idle_.media_playing = false;
    live_track_key_.clear();
    media_artwork_.clear();
    ensure_media_timer_state();
    set_hit_region_for_state(expanded_);
    update_spring_targets(true);
    render_frame();

    smtc_monitor_.start(hwnd_, kMsgNotchSmtcUpdate);
    lyrics_fetcher_.start(hwnd_, kMsgNotchLyricsUpdate);
}

void NotchWindow::handle_smtc_update() {
    if (!live_media_enabled_) return;
    if (!settings_.media_enabled) {
        if (media_.has_media || media_.is_playing || idle_.media_playing) {
            media_.has_media = false;
            media_.is_playing = false;
            idle_.media_playing = false;
            ensure_media_timer_state();
            render_frame();
        }
        return;
    }
    SmtcMediaSnapshot snap = smtc_monitor_.latest_snapshot();
    bool was_playing = media_.is_playing;
    bool had_media = media_.has_media;
    std::string prev_title = media_.title;
    std::string prev_artist = media_.artist;
    std::string prev_art = media_.album_art_path;
    std::string new_key = snap.has_media ? (snap.title + "|" + snap.artist) : std::string{};
    bool track_changed = (new_key != live_track_key_);

    media_.has_media = snap.has_media;
    media_.is_playing = snap.has_media && snap.is_playing;
    media_.title = snap.title;
    media_.artist = snap.artist;
    media_.album = snap.album;
    media_.app_source = snap.app_source.empty() ? "Media" : snap.app_source;
    media_.album_art_path = snap.album_art_data_url;
    media_.duration_sec = snap.duration_sec;

    if (!media_inter_.is_seeking) {
        if (track_changed || !media_.is_playing || std::abs(media_.position_sec - snap.position_sec) > 0.75) {
            media_.position_sec = snap.position_sec;
        }
    }

    idle_.media_playing = media_.has_media && media_.is_playing;
    idle_.media_title = media_.title;
    idle_.media_artist = media_.artist;

    if (track_changed) {
        if (!replay_active_ && !prev_title.empty()) {
            media_.queue_history.erase(
                std::remove_if(media_.queue_history.begin(), media_.queue_history.end(),
                    [&](const NotchQueueTrackItem& q) { return q.title == prev_title && q.artist == prev_artist; }),
                media_.queue_history.end()
            );
            media_.queue_history.insert(media_.queue_history.begin(), NotchQueueTrackItem{ prev_title, prev_artist, prev_art });
            if (media_.queue_history.size() > 12) media_.queue_history.resize(12);
        }
        // Track exact linear session timeline so Recently Played knows whether a target is Prev or Next
        if (snap.has_media && !snap.title.empty()) {
            emit_action("get_lyrics_offset", snap.title, snap.artist);
            std::string norm_new = normalize_track_title_lower(snap.title);
            if (timeline_pos_ > 0 &&
                normalize_track_title_lower(session_timeline_[static_cast<size_t>(timeline_pos_ - 1)].title) == norm_new) {
                --timeline_pos_;
            } else if (timeline_pos_ >= 0 && timeline_pos_ + 1 < static_cast<int>(session_timeline_.size()) &&
                       normalize_track_title_lower(session_timeline_[static_cast<size_t>(timeline_pos_ + 1)].title) == norm_new) {
                ++timeline_pos_;
            } else {
                int found_idx = -1;
                for (int i = static_cast<int>(session_timeline_.size()) - 1; i >= 0; --i) {
                    if (normalize_track_title_lower(session_timeline_[static_cast<size_t>(i)].title) == norm_new) {
                        found_idx = i;
                        break;
                    }
                }
                if (found_idx >= 0) {
                    timeline_pos_ = found_idx;
                } else {
                    if (timeline_pos_ >= 0 && timeline_pos_ + 1 < static_cast<int>(session_timeline_.size())) {
                        session_timeline_.resize(static_cast<size_t>(timeline_pos_ + 1));
                    }
                    session_timeline_.push_back(NotchQueueTrackItem{ snap.title, snap.artist, snap.album_art_data_url });
                    if (session_timeline_.size() > 24) {
                        session_timeline_.erase(session_timeline_.begin());
                    }
                    timeline_pos_ = static_cast<int>(session_timeline_.size()) - 1;
                }
            }
            if (timeline_pos_ >= 0 && timeline_pos_ < static_cast<int>(session_timeline_.size()) &&
                !snap.album_art_data_url.empty()) {
                session_timeline_[static_cast<size_t>(timeline_pos_)].album_art_data_url = snap.album_art_data_url;
            }
        }
        live_track_key_ = new_key;
        media_.lyrics.clear();
        media_.lyrics_synced = true;
        media_.lyrics_instrumental = false;
        media_.lyrics_offset_sec = 0.0;
        media_.active_lyrics_provider_id.clear();
        media_.provider_dropdown_open = false;
        media_inter_.scroll_initialized = false;
        idle_ov_inter_.prev_lyric_line_idx = -1;
        idle_ov_inter_.last_lyric_line_idx = -1;
        idle_ov_inter_.lyric_fade_t = 1.0f;
        idle_ov_inter_.idle_lyric_scroll_init = false;
        idle_ov_inter_.lyric_marquee_sec = 0.0f;
        if (snap.has_media) {
            std::string entry = snap.artist.empty() ? snap.title : (snap.title + " — " + snap.artist);
            media_.queue_titles.erase(
                std::remove(media_.queue_titles.begin(), media_.queue_titles.end(), entry),
                media_.queue_titles.end()
            );
            media_.queue_titles.insert(media_.queue_titles.begin(), entry);
            if (media_.queue_titles.size() > 8) media_.queue_titles.resize(8);
            media_.lyrics_loading = true;
            media_.lyrics_provider = tr("Mencari…", "Searching…");
            lyrics_fetcher_.request_lyrics(snap.title, snap.artist, snap.duration_sec, media_.selected_lyrics_provider, false);
        } else {
            media_.lyrics_loading = false;
            media_.lyrics_provider = tr("Otomatis", "Auto");
            media_artwork_.clear();
        }
    } else if (timeline_pos_ >= 0 && timeline_pos_ < static_cast<int>(session_timeline_.size()) &&
               !snap.album_art_data_url.empty()) {
        session_timeline_[static_cast<size_t>(timeline_pos_)].album_art_data_url = snap.album_art_data_url;
    }

    if (replay_active_ && track_changed) {
        tick_queue_replay();
    }

    ensure_media_timer_state();
    if (!expanded_) {
        if (track_changed || was_playing != media_.is_playing || had_media != media_.has_media) {
            set_hit_region_for_state(false);
            update_spring_targets(false);
            start_anim_timer();
        } else {
            request_render();
        }
    } else if (!frame_state_.notif_active && !frame_state_.settings_active && frame_state_.current_tab_idx == 0) {
        request_render();
    }
}

void NotchWindow::stop_queue_replay() {
    if (hwnd_ && replay_active_) {
        KillTimer(hwnd_, kNotchReplayTimerId);
    }
    replay_active_ = false;
    replay_target_title_.clear();
    replay_title_before_.clear();
    replay_steps_remaining_ = 0;
    replay_phase_ = 0;
    replay_retried_restart_ = false;
    media_.replaying_history_index = -1;
}

void NotchWindow::start_queue_replay(int display_idx) {
    auto hist = collect_display_queue_history(media_);
    if (display_idx < 0 || display_idx >= static_cast<int>(hist.size())) return;
    NotchQueueTrackItem target = *hist[static_cast<size_t>(display_idx)];
    std::string target_norm = normalize_track_title_lower(target.title);
    if (target_norm.empty()) return;

    if (is_secondary_instance_ && queue_replay_cb_) {
        queue_replay_cb_(display_idx);
        return;
    }
    if (!live_media_enabled_) {
        // Demo mode: swap cleanly to the clicked history track
        NotchQueueTrackItem prev{ media_.title, media_.artist, media_.album_art_path };
        media_.title = target.title;
        media_.artist = target.artist;
        media_.album_art_path = target.album_art_data_url;
        media_.position_sec = 0.0;
        media_.is_playing = true;
        idle_.media_playing = true;
        idle_.media_title = media_.title;
        idle_.media_artist = media_.artist;
        if (!prev.title.empty()) {
            media_.queue_history.erase(
                std::remove_if(media_.queue_history.begin(), media_.queue_history.end(),
                    [&](const NotchQueueTrackItem& q) { return q.title == prev.title && q.artist == prev.artist; }),
                media_.queue_history.end()
            );
            media_.queue_history.insert(media_.queue_history.begin(), prev);
        }
        render_frame();
        return;
    }

    stop_queue_replay();
    std::string cur_norm = normalize_track_title_lower(media_.title);
    if (cur_norm == target_norm) {
        if (!media_.is_playing) smtc_monitor_.send_control(SmtcControlKind::Play);
        render_frame();
        return;
    }

    // Decide exact direction (Prev vs Next) & step count from the session timeline
    bool go_next = false;
    int max_steps = std::min(display_idx + 2, 8);
    if (timeline_pos_ >= 0 && timeline_pos_ < static_cast<int>(session_timeline_.size())) {
        int found_pos = -1;
        for (int i = static_cast<int>(session_timeline_.size()) - 1; i >= 0; --i) {
            if (normalize_track_title_lower(session_timeline_[static_cast<size_t>(i)].title) == target_norm) {
                found_pos = i;
                break;
            }
        }
        if (found_pos >= 0 && found_pos != timeline_pos_) {
            int delta = found_pos - timeline_pos_;
            go_next = (delta > 0);
            max_steps = std::min(std::abs(delta) + 1, 10);
        }
    }

    replay_active_ = true;
    replay_target_title_ = target_norm;
    replay_go_next_ = go_next;
    replay_steps_remaining_ = max_steps;
    replay_phase_ = 1;
    replay_retried_restart_ = false;
    replay_title_before_ = cur_norm;
    uint64_t first_wait_ms = (!replay_go_next_ && media_.position_sec > 3.0) ? 650 : 1600;
    replay_deadline_ms_ = GetTickCount64() + first_wait_ms;
    media_.replaying_history_index = display_idx;

    smtc_monitor_.send_control(replay_go_next_ ? SmtcControlKind::Next : SmtcControlKind::Prev);
    if (hwnd_) {
        SetTimer(hwnd_, kNotchReplayTimerId, 75, nullptr);
    }
    render_frame();
}

void NotchWindow::tick_queue_replay() {
    if (!replay_active_) return;
    uint64_t now = GetTickCount64();
    std::string cur_norm = normalize_track_title_lower(media_.title);

    if (cur_norm == replay_target_title_) {
        stop_queue_replay();
        if (!media_.is_playing) {
            smtc_monitor_.send_control(SmtcControlKind::Play);
        }
        render_frame();
        return;
    }

    if (replay_phase_ == 1) {
        // Waiting for SMTC to confirm the track actually changed
        if (!cur_norm.empty() && cur_norm != replay_title_before_) {
            replay_phase_ = 2;
            replay_deadline_ms_ = now + 220; // Let SMTC settle before next step (no overshoot)
        } else if (now >= replay_deadline_ms_) {
            if (!replay_go_next_ && !replay_retried_restart_) {
                // Spotify / YTM / Apple Music restart current track on 1st Prev past ~3s; 2nd Prev steps back
                replay_retried_restart_ = true;
                replay_deadline_ms_ = now + 2000;
                smtc_monitor_.send_control(SmtcControlKind::Prev);
            } else {
                stop_queue_replay();
                render_frame();
            }
        }
    } else if (replay_phase_ == 2) {
        if (now >= replay_deadline_ms_) {
            --replay_steps_remaining_;
            if (replay_steps_remaining_ <= 0) {
                stop_queue_replay();
                render_frame();
            } else {
                replay_title_before_ = cur_norm;
                replay_phase_ = 1;
                replay_retried_restart_ = true; // Track is at 0:00 after step 0
                replay_deadline_ms_ = now + 1800;
                smtc_monitor_.send_control(replay_go_next_ ? SmtcControlKind::Next : SmtcControlKind::Prev);
            }
        }
    }
}

void NotchWindow::handle_lyrics_update() {
    if (!live_media_enabled_) return;
    FetchedLyricsResult res = lyrics_fetcher_.take_latest_result();
    if (res.track_key != live_track_key_) return;
    if (!res.requested_provider_id.empty() && res.requested_provider_id != media_.selected_lyrics_provider) return;

    media_.lyrics_loading = false;
    media_.lyrics_instrumental = res.instrumental;
    media_.lyrics_synced = res.synced;
    if (res.found && res.instrumental) {
        media_.lyrics.clear();
        media_.active_lyrics_provider_id = res.provider_id;
        media_.lyrics_provider = res.provider_name;
    } else if (res.found && !res.lines.empty()) {
        media_.lyrics = std::move(res.lines);
        media_.active_lyrics_provider_id = res.provider_id;
        media_.lyrics_provider = res.provider_name;
    } else {
        media_.lyrics.clear();
        media_.active_lyrics_provider_id.clear();
        media_.lyrics_provider = tr("Tidak ditemukan", "Not found");
    }
    media_inter_.scroll_initialized = false;
    idle_ov_inter_.prev_lyric_line_idx = -1;
    idle_ov_inter_.last_lyric_line_idx = -1;
    idle_ov_inter_.lyric_fade_t = 1.0f;
    idle_ov_inter_.idle_lyric_scroll_init = false;
    idle_ov_inter_.lyric_marquee_sec = 0.0f;

    if (!expanded_) {
        set_hit_region_for_state(false);
        update_spring_targets(false);
        start_anim_timer();
    } else if (!frame_state_.notif_active && !frame_state_.settings_active && frame_state_.current_tab_idx == 0) {
        request_render();
    }
}

void NotchWindow::set_expanded(bool expanded) {
    if (expanded) {
        drag_opened_from_idle_ = false;
    }
    if (expanded && is_quick_capture_active()) {
        quick_capture_ = NotchQuickCaptureState{};
        quick_capture_inter_ = NotchQuickCaptureInteraction{};
        set_quick_capture_activatable(false);
    }
    if (expanded_ == expanded) return;
    expanded_ = expanded;
    expand_morph_in_flight_ = expanded_;
    // Open hit region ONCE before animation starts (never call SetWindowRgn per-frame!)
    if (expanded_) {
        if (compact_hover_timer_active_ && hwnd_) {
            KillTimer(hwnd_, kNotchCompactHoverTimerId);
            compact_hover_timer_active_ = false;
        }
        expanded_opened_at_ms_ = GetTickCount64();
        outside_mouse_was_down_ = ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0)
            || ((GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0);
        if (hwnd_ && !click_outside_timer_active_) {
            SetTimer(hwnd_, kNotchClickOutsideTimerId, 30, nullptr);
            click_outside_timer_active_ = true;
        }
        if (frame_state_.current_tab_idx == 0 && media_.lyrics_synced && !media_.lyrics.empty()) {
            const float lyrics_w = (cfg_.tab_size_preset == NotchSizePreset::Large) ? 356.0f : 296.0f;
            step_notch_lyrics_scroll(media_, media_inter_, 0.0f, shared_ ? shared_->dwrite_factory() : nullptr, lyrics_w);
        }
        if (!frame_state_.notif_active && !frame_state_.settings_active &&
            frame_state_.current_tab_idx == kNotchAiChatTabId) {
            ai_has_unread_reply_ = false;
            if (ai_chat_.auto_follow_bottom && shared_) {
                float max_s = ai_chat_compute_max_scroll_y(shared_->dwrite_factory(), ai_chat_expanded_content_rect(), ai_chat_);
                ai_chat_.scroll_y = max_s;
                ai_chat_.scroll_target_y = max_s;
            }
        }
        set_hit_region_for_state(true);
    } else {
        if (click_outside_timer_active_ && hwnd_) {
            KillTimer(hwnd_, kNotchClickOutsideTimerId);
            click_outside_timer_active_ = false;
        }
        reset_pointer_drag_state();
        cancel_auto_collapse();
        collapsed_at_ms_ = GetTickCount64();
        frame_state_.bottom_nav_hovered = false;
        bottom_nav_leave_at_ms_ = 0;
        tab_trans_valid_ = false;
        tab_prev_bmp_ = nullptr;
        ai_chat_.input_focused = false;
        ai_chat_.input_all_selected = false;
        ai_chat_.tall_expanded = false;
        ai_chat_.model_dropdown_open = false;
        ai_chat_.history_open = false;
        set_quick_capture_activatable(false);
    }
    ensure_media_timer_state();
    if (!expanded_) {
        poll_auto_compact_state();
    }
    update_spring_targets(false);
    start_anim_timer();
    // Immediately advance 1st frame on the exact millisecond of hover/click (zero startup latency!)
    if (qpc_freq_.QuadPart > 0) {
        LARGE_INTEGER now_qpc{};
        QueryPerformanceCounter(&now_qpc);
        double first_step_s = std::clamp(static_cast<double>(frame_interval_ms_) / 1000.0, 0.006, 0.016);
        last_qpc_.QuadPart = now_qpc.QuadPart - static_cast<LONGLONG>(first_step_s * static_cast<double>(qpc_freq_.QuadPart));
        has_last_qpc_ = true;
    }
    tick_animation();
}

void NotchWindow::sync_canvas_bounds() {
    float safe_dpr = std::max(1.0f, dpr_);
    float max_w_dip = std::max(280.0f, static_cast<float>(mon_.bounds.width()) / safe_dpr);
    float max_h_dip = std::max(220.0f, static_cast<float>(mon_.bounds.height()) / safe_dpr);
    canvas_w_dip_ = std::min(860.0f, max_w_dip);
    canvas_h_dip_ = std::min(488.0f, max_h_dip);
}

void NotchWindow::clear_shelf_transfer_state() {
    shelf_.transfer_mode = NotchShelfTransferMode::Idle;
    shelf_.transfer_url.clear();
    shelf_.transfer_qr_size = 0;
    shelf_.transfer_qr_bits.clear();
    shelf_.link_copied = false;
}

void NotchWindow::set_dock_edge_inset_px(int px) {
    int clamped = std::clamp(px, 0, 180);
    if (dock_edge_inset_px_ != clamped) {
        dock_edge_inset_px_ = clamped;
        update_window_placement();
        render_frame();
    }
}

void NotchWindow::update_window_placement() {
    if (!hwnd_) return;
    sync_canvas_bounds();
    NotchRectPx rc = compute_notch_window_rect(
        cfg_,
        mon_.bounds.left,
        mon_.bounds.top,
        mon_.bounds.width(),
        mon_.bounds.height(),
        canvas_w_dip_,
        canvas_h_dip_,
        dpr_
    );
    if (dock_edge_inset_px_ > 0) {
        if (cfg_.position == NotchPosition::Top || cfg_.position == NotchPosition::TopLeft || cfg_.position == NotchPosition::TopRight) {
            rc.y += dock_edge_inset_px_;
        } else if (cfg_.position == NotchPosition::Bottom || cfg_.position == NotchPosition::BottomLeft || cfg_.position == NotchPosition::BottomRight) {
            rc.y -= dock_edge_inset_px_;
        } else if (cfg_.position == NotchPosition::Left) {
            rc.x += dock_edge_inset_px_;
        } else if (cfg_.position == NotchPosition::Right) {
            rc.x -= dock_edge_inset_px_;
        }
    }
    win_screen_x_ = rc.x;
    win_screen_y_ = rc.y;
    UINT flags = SWP_NOACTIVATE | (pending_initial_reveal_ ? 0u : SWP_SHOWWINDOW);
    SetWindowPos(hwnd_, HWND_TOPMOST, rc.x, rc.y, rc.w, rc.h, flags);
}

bool NotchWindow::is_auto_compact_active() const {
    return !expanded_ && settings_.auto_compact && (host_compact_override_ || auto_compact_triggered_);
}

NotchIdleMode NotchWindow::resolve_idle_mode() const {
    if (quick_capture_.kind == NotchQuickCaptureKind::QuickTodo) {
        return NotchIdleMode::QuickTodo;
    }
    if (quick_capture_.kind == NotchQuickCaptureKind::QuickNote) {
        return NotchIdleMode::QuickNote;
    }
    uint64_t now = GetTickCount64();
    if (prayer_toast_.active && (prayer_toast_.expires_at_ms == 0 || now < prayer_toast_.expires_at_ms)) {
        return NotchIdleMode::PrayerToast;
    }
    if (water_toast_.kind != NotchWaterToastKind::None && (water_toast_.expires_at_ms == 0 || now < water_toast_.expires_at_ms)) {
        return NotchIdleMode::WaterToast;
    }
    if (idle_notif_.kind != NotchIdleNotifKind::None && (idle_notif_.expires_at_ms == 0 || now < idle_notif_.expires_at_ms)) {
        return (idle_notif_.kind == NotchIdleNotifKind::Greeting)
            ? NotchIdleMode::NotifGreeting
            : NotchIdleMode::NotifBanner;
    }
    if (hud_.kind != NotchHudKind::None && now < hud_.active_until_ms) {
        return NotchIdleMode::NotifHud;
    }
    if (pomo_alert_.active) {
        return NotchIdleMode::PomoCompleteAlert;
    }
    if (is_auto_compact_active()) {
        return NotchIdleMode::Compact;
    }
    if (pomo_.is_running && pomo_.settings.show_idle_timer) {
        return NotchIdleMode::PomoIdle;
    }
    if (media_.has_media && media_.is_playing) {
        return (media_.show_lyrics && !media_.miniplayer_open)
            ? NotchIdleMode::LyricsIdle
            : NotchIdleMode::MediaIdle;
    }
    return NotchIdleMode::StandardIdle;
}

bool NotchWindow::is_interactive_toast_mode(NotchIdleMode mode) const {
    return mode == NotchIdleMode::QuickTodo ||
           mode == NotchIdleMode::QuickNote ||
           mode == NotchIdleMode::PrayerToast ||
           mode == NotchIdleMode::WaterToast ||
           mode == NotchIdleMode::NotifBanner ||
           mode == NotchIdleMode::NotifGreeting ||
           mode == NotchIdleMode::NotifHud ||
           mode == NotchIdleMode::PomoCompleteAlert;
}

void NotchWindow::ensure_media_timer_state() {
    if (!hwnd_) return;
    NotchIdleMode im = resolve_idle_mode();
    bool need_timer = expanded_ ||
        (im == NotchIdleMode::NotifGreeting) ||
        (media_.has_media && media_.is_playing && (im == NotchIdleMode::LyricsIdle || im == NotchIdleMode::MediaIdle)) ||
        (idle_.ai_thinking && (im == NotchIdleMode::StandardIdle || im == NotchIdleMode::Compact ||
                               im == NotchIdleMode::MediaIdle || im == NotchIdleMode::LyricsIdle));
    UINT desired_ms = (expanded_ || im == NotchIdleMode::NotifGreeting) ? 16u : 33u;
    if (need_timer && (!media_timer_active_ || media_timer_interval_ms_ != desired_ms)) {
        QueryPerformanceCounter(&last_media_qpc_);
        has_last_media_qpc_ = true;
        SetTimer(hwnd_, kNotchMediaTimerId, desired_ms, nullptr);
        media_timer_active_ = true;
        media_timer_interval_ms_ = desired_ms;
    } else if (!need_timer && media_timer_active_) {
        KillTimer(hwnd_, kNotchMediaTimerId);
        media_timer_active_ = false;
        media_timer_interval_ms_ = 0;
        has_last_media_qpc_ = false;
    }
}

void NotchWindow::show_idle_notif(
    NotchIdleNotifKind kind,
    const std::string& app,
    const std::string& title,
    const std::string& body,
    bool compact_pill,
    uint32_t duration_ms,
    bool is_night,
    const std::string& notif_id,
    const std::string& aumid,
    uint32_t windows_id
) {
    uint64_t now = GetTickCount64();
    idle_notif_.kind = kind;
    idle_notif_.notif_id = notif_id;
    idle_notif_.app_name = app;
    idle_notif_.aumid = aumid;
    idle_notif_.windows_id = windows_id;
    idle_notif_.title = title;
    idle_notif_.body = body;
    idle_notif_.compact_pill = compact_pill;
    idle_notif_.is_night = is_night;
    idle_notif_.greeting_expanded = false;
    idle_notif_.greeting_expand_t = 0.0f;
    idle_notif_.greeting_stage2_ms = (kind == NotchIdleNotifKind::Greeting) ? (now + 3000) : 0;
    idle_notif_.created_ms = now;
    idle_notif_.duration_ms = (kind == NotchIdleNotifKind::Greeting && duration_ms < 6000 && duration_ms > 0) ? 6000u : duration_ms;
    idle_notif_.expires_at_ms = (idle_notif_.duration_ms > 0) ? (now + idle_notif_.duration_ms) : 0;
    ensure_media_timer_state();
    if (!expanded_) {
        set_hit_region_for_state(false);
        update_spring_targets(false);
        render_pending_ = true;
        start_anim_timer();
    }
}

void NotchWindow::show_water_toast(NotchWaterToastKind kind, int logged_ml, uint32_t duration_ms) {
    uint64_t now = GetTickCount64();
    water_toast_.kind = kind;
    water_toast_.logged_amount_ml = logged_ml;
    water_toast_.expires_at_ms = (duration_ms > 0) ? (now + duration_ms) : 0;
    if (!expanded_) {
        set_hit_region_for_state(false);
        update_spring_targets(false);
        render_pending_ = true;
        start_anim_timer();
    }
}

void NotchWindow::show_prayer_toast(bool is_prayer_time, int prayer_idx, int mins_left, uint32_t duration_ms) {
    if (!demo_mode_ && !frame_state_.tab_order.empty() && notch_tab_position(frame_state_.tab_order, 10) < 0) {
        if (is_prayer_time) {
            emit_action("stop_adzan");
        }
        return;
    }
    uint64_t now = GetTickCount64();
    // Prayer toast outranks any open panel (1:1 App.tsx variant priority)
    if (is_quick_capture_active()) close_quick_capture();
    if (expanded_) set_expanded(false);
    prayer_toast_.active = true;
    prayer_toast_.is_prayer_time = is_prayer_time;
    prayer_toast_.prayer_index = std::clamp(prayer_idx, 0, 4);
    prayer_toast_.minutes_left = mins_left;
    prayer_toast_.location_name = prayer_.location_name.empty() ? "Jakarta" : prayer_.location_name;
    prayer_toast_.expires_at_ms = (duration_ms > 0) ? (now + duration_ms) : 0;
    static constexpr float kPrayerOrbitTargets[5] = { 0.24f, 0.50f, 0.72f, 0.86f, 0.76f };
    BOOL anim_enabled = TRUE;
    SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &anim_enabled, 0);
    // Reduced motion: mark the glide as already finished so the tick loop never starts it
    prayer_toast_.orbit_elapsed_sec = anim_enabled ? 0.0f : 1000.0f;
    prayer_toast_.orbit_t = (is_prayer_time && anim_enabled)
        ? 0.04f
        : kPrayerOrbitTargets[prayer_toast_.prayer_index];
    if (!expanded_) {
        set_hit_region_for_state(false);
        update_spring_targets(false);
        render_pending_ = true;
        start_anim_timer();
    }
}

void NotchWindow::set_quick_capture_activatable(bool activatable) {
    if (!hwnd_ || demo_mode_) return;
    LONG_PTR ex = GetWindowLongPtrW(hwnd_, GWL_EXSTYLE);
    LONG_PTR next = activatable ? (ex & ~static_cast<LONG_PTR>(WS_EX_NOACTIVATE))
                                : (ex | static_cast<LONG_PTR>(WS_EX_NOACTIVATE));
    if (next != ex) {
        SetWindowLongPtrW(hwnd_, GWL_EXSTYLE, next);
    }
}

void NotchWindow::open_quick_capture(NotchQuickCaptureKind kind, const std::string& shortcut_label) {
    if (kind == NotchQuickCaptureKind::None) {
        close_quick_capture();
        return;
    }
    if (quick_capture_.kind == kind && !expanded_) {
        close_quick_capture();
        return;
    }
    if (expanded_) {
        set_expanded(false);
    }
    idle_notif_.kind = NotchIdleNotifKind::None;
    water_toast_.kind = NotchWaterToastKind::None;
    prayer_toast_.active = false;

    quick_capture_ = NotchQuickCaptureState{};
    quick_capture_.kind = kind;
    quick_capture_.shortcut_label = shortcut_label;
    quick_capture_.opened_at_ms = GetTickCount64();
    quick_capture_.caret_visible = true;
    quick_capture_inter_ = NotchQuickCaptureInteraction{};

    if (hwnd_) {
        set_quick_capture_activatable(true);
        if (!IsWindowVisible(hwnd_)) {
            pending_initial_reveal_ = false;
            ShowWindow(hwnd_, SW_SHOW);
        }
        if (!SetForegroundWindow(hwnd_)) {
            HWND fg = GetForegroundWindow();
            DWORD fg_tid = fg ? GetWindowThreadProcessId(fg, nullptr) : 0;
            DWORD cur_tid = GetCurrentThreadId();
            bool attached = (fg_tid != 0 && fg_tid != cur_tid && AttachThreadInput(cur_tid, fg_tid, TRUE) != FALSE);
            BringWindowToTop(hwnd_);
            SetForegroundWindow(hwnd_);
            SetFocus(hwnd_);
            if (attached) {
                AttachThreadInput(cur_tid, fg_tid, FALSE);
            }
        } else {
            SetFocus(hwnd_);
        }
        outside_mouse_was_down_ = ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0)
            || ((GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0);
        if (!click_outside_timer_active_) {
            SetTimer(hwnd_, kNotchClickOutsideTimerId, 30, nullptr);
            click_outside_timer_active_ = true;
        }
    }

    set_hit_region_for_state(false);
    update_spring_targets(false);
    ensure_media_timer_state();
    start_anim_timer();
}

void NotchWindow::close_quick_capture() {
    if (!is_quick_capture_active()) return;
    quick_capture_ = NotchQuickCaptureState{};
    quick_capture_inter_ = NotchQuickCaptureInteraction{};
    set_quick_capture_activatable(false);
    if (!expanded_ && click_outside_timer_active_ && hwnd_) {
        KillTimer(hwnd_, kNotchClickOutsideTimerId);
        click_outside_timer_active_ = false;
    }
    close_grace_until_ms_ = GetTickCount64() + 320;
    set_hit_region_for_state(expanded_);
    update_spring_targets(false);
    ensure_media_timer_state();
    start_anim_timer();
}

void NotchWindow::commit_quick_capture() {
    if (!is_quick_capture_active() || quick_capture_.saved) return;
    size_t a = quick_capture_.input_text.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return;
    size_t b = quick_capture_.input_text.find_last_not_of(" \t\r\n");
    std::string trimmed = quick_capture_.input_text.substr(a, b - a + 1);
    uint64_t now = GetTickCount64();

    if (quick_capture_.kind == NotchQuickCaptureKind::QuickTodo) {
        std::string title = trimmed;
        if (quick_capture_.manual_preset < 0 && quick_capture_.nlp.has_date && !quick_capture_.nlp.clean_text.empty()) {
            title = quick_capture_.nlp.clean_text;
        }
        NotchTodoItem item{};
        item.id = todo_.next_id++;
        item.text = title;
        item.completed = false;
        item.due_at_ms = quick_capture_.effective_due_at_ms();
        if (item.due_at_ms > 0) {
            item.due_badge = quick_capture_.effective_due_badge();
            item.due_time = quick_capture_.effective_due_time();
            item.is_upcoming = quick_capture_.effective_is_upcoming();
            item.due_status = NotchTodoDueStatus::Upcoming;
            item.remind_on_time = true;
            item.remind_10m = quick_capture_.remind_10m;
            item.remind_1h = false;
            static const char* kRep[5] = { "", "Daily", "Weekdays", "Weekly", "Monthly" };
            item.repeat_badge = kRep[std::clamp(quick_capture_.repeat_idx, 0, 4)];
        }
        todo_.items.insert(todo_.items.begin(), item);
        sync_store_section_to_host("todos");
        if (settings_.sound_fx) emit_action("play_sound", "task_complete");

        quick_capture_.saved = true;
        quick_capture_.saved_id = item.id;
        quick_capture_.saved_title = item.text;
        quick_capture_.saved_badge = item.due_badge;
        quick_capture_.saved_at_ms = now;
        quick_capture_.auto_close_at_ms = now + 5000;
        quick_capture_.selected_idx = 0;
    } else if (quick_capture_.kind == NotchQuickCaptureKind::QuickNote) {
        SYSTEMTIME st_now{};
        GetLocalTime(&st_now);
        char tbuf[16]{};
        std::snprintf(tbuf, sizeof(tbuf), "%02u:%02u", st_now.wHour, st_now.wMinute);

        size_t nl = trimmed.find('\n');
        std::string first_line = (nl == std::string::npos) ? trimmed : trimmed.substr(0, nl);
        notch_utf8_truncate_bytes(first_line, 64);

        NotchNoteItem note{};
        note.id = notes_.next_id++;
        note.title = first_line.empty() ? tr("Catatan Baru", "New Note") : first_line;
        note.content = trimmed;
        note.color_idx = std::clamp(quick_capture_.note_color_idx, 0, 3);
        note.pinned = quick_capture_.note_pinned;
        note.time_label = tbuf;

        notes_.notes.insert(notes_.notes.begin(), note);
        sync_store_section_to_host("notes");
        if (settings_.sound_fx) emit_action("play_sound", "task_complete");

        quick_capture_.saved = true;
        quick_capture_.saved_id = note.id;
        quick_capture_.saved_title = note.title;
        quick_capture_.saved_at_ms = now;
        quick_capture_.auto_close_at_ms = now + 5000;
    }

    set_hit_region_for_state(false);
    update_spring_targets(false);
    start_anim_timer();
}

void NotchWindow::undo_quick_capture() {
    if (!is_quick_capture_active() || !quick_capture_.saved) return;
    if (quick_capture_.kind == NotchQuickCaptureKind::QuickTodo && quick_capture_.saved_id > 0) {
        auto& vec = todo_.items;
        vec.erase(std::remove_if(vec.begin(), vec.end(), [&](const NotchTodoItem& it) {
            return it.id == quick_capture_.saved_id;
        }), vec.end());
        sync_store_section_to_host("todos");
    } else if (quick_capture_.kind == NotchQuickCaptureKind::QuickNote && quick_capture_.saved_id > 0) {
        auto& vec = notes_.notes;
        vec.erase(std::remove_if(vec.begin(), vec.end(), [&](const NotchNoteItem& it) {
            return it.id == quick_capture_.saved_id;
        }), vec.end());
        sync_store_section_to_host("notes");
    }
    quick_capture_.saved = false;
    quick_capture_.saved_id = -1;
    quick_capture_.saved_title.clear();
    quick_capture_.auto_close_at_ms = 0;
    quick_capture_.caret_visible = true;
    if (hwnd_) SetFocus(hwnd_);
    set_hit_region_for_state(false);
    update_spring_targets(false);
    start_anim_timer();
}

void NotchWindow::check_idle_toast_expiry() {
    uint64_t now = GetTickCount64();
    bool changed = false;
    // Pause toast expiry while user is actively hovering the toast so they can click buttons comfortably
    NotchIdleMode cur = resolve_idle_mode();
    bool pause_expiry = (!expanded_ && hovering_ && is_interactive_toast_mode(cur));
    if (pause_expiry) {
        if (idle_notif_.kind != NotchIdleNotifKind::None && idle_notif_.expires_at_ms > 0 && idle_notif_.expires_at_ms < now + 900) {
            idle_notif_.expires_at_ms = now + 900;
        }
        if (water_toast_.kind != NotchWaterToastKind::None && water_toast_.expires_at_ms > 0 && water_toast_.expires_at_ms < now + 1200) {
            water_toast_.expires_at_ms = now + 1200;
        }
        if (prayer_toast_.active && prayer_toast_.expires_at_ms > 0 && prayer_toast_.expires_at_ms < now + 1200) {
            prayer_toast_.expires_at_ms = now + 1200;
        }
        if (quick_capture_.saved && quick_capture_.auto_close_at_ms > 0 && quick_capture_.auto_close_at_ms < now + 1200) {
            quick_capture_.auto_close_at_ms = now + 1200;
        }
        return;
    }
    if (is_quick_capture_active() && quick_capture_.saved && quick_capture_.auto_close_at_ms > 0 && now >= quick_capture_.auto_close_at_ms) {
        close_quick_capture();
        return;
    }
    if (hud_.kind != NotchHudKind::None && now >= hud_.active_until_ms) {
        hud_.kind = NotchHudKind::None;
        changed = true;
    }
    if (idle_notif_.kind != NotchIdleNotifKind::None && idle_notif_.expires_at_ms > 0 && now >= idle_notif_.expires_at_ms) {
        if (idle_notif_.kind == NotchIdleNotifKind::Greeting) {
            greeting_video_.clear();
        }
        idle_notif_.kind = NotchIdleNotifKind::None;
        changed = true;
    }
    if (water_toast_.kind != NotchWaterToastKind::None && water_toast_.expires_at_ms > 0 && now >= water_toast_.expires_at_ms) {
        water_toast_.kind = NotchWaterToastKind::None;
        changed = true;
    }
    if (prayer_toast_.active && prayer_toast_.expires_at_ms > 0 && now >= prayer_toast_.expires_at_ms) {
        if (prayer_toast_.is_prayer_time) emit_action("stop_adzan");
        prayer_toast_.active = false;
        changed = true;
    }
    if (changed && !expanded_) {
        set_hit_region_for_state(false);
        update_spring_targets(false);
        ensure_media_timer_state();
        start_anim_timer();
    }
}

void NotchWindow::poll_auto_compact_state() {
    bool next_triggered = false;
    if (settings_.auto_compact) {
        HWND fg = find_active_user_window(GetCurrentProcessId());
        if (fg) {
            bool on_this_monitor = true;
            HMONITOR hmon = MonitorFromWindow(fg, MONITOR_DEFAULTTONEAREST);
            MONITORINFO mi{};
            mi.cbSize = sizeof(mi);
            if (hmon && GetMonitorInfoW(hmon, &mi)) {
                on_this_monitor = (mi.rcMonitor.left == mon_.bounds.left && mi.rcMonitor.top == mon_.bounds.top);
            }
            if (on_this_monitor) {
                DWORD pid = 0;
                GetWindowThreadProcessId(fg, &pid);
                std::string exe = (pid != 0) ? query_exe_basename_lower(pid) : std::string{};
                if (!exe.empty() && exe != "gili.exe" && exe != "gili-taskbar.exe") {
                    next_triggered = settings_.auto_compact_maximized
                        ? is_window_maximized_or_full_workarea(fg, exe)
                        : is_browser_exe_lower(exe);
                }
            }
        }
    }
    if (next_triggered != auto_compact_triggered_) {
        bool prev_active = is_auto_compact_active();
        auto_compact_triggered_ = next_triggered;
        if (!expanded_ && is_auto_compact_active() != prev_active) {
            if (!is_auto_compact_active()) {
                set_hit_region_for_state(false);
            }
            update_spring_targets(false);
            ensure_media_timer_state();
            start_anim_timer();
        }
    }
}

float NotchWindow::expanded_content_scale() const {
    return notch_expanded_content_scale(cfg_.tab_size_preset);
}

D2D1_POINT_2F NotchWindow::expanded_scale_pivot(const D2D1_RECT_F& body_rect) const {
    float px = (body_rect.left + body_rect.right) * 0.5f;
    if (is_left_notch_position(cfg_.position)) px = body_rect.left;
    else if (is_right_notch_position(cfg_.position)) px = body_rect.right;

    float py = (body_rect.top + body_rect.bottom) * 0.5f;
    if (is_top_notch_position(cfg_.position)) py = body_rect.top;
    else if (is_bottom_notch_position(cfg_.position)) py = body_rect.bottom;

    return D2D1::Point2F(px, py);
}

D2D1_RECT_F NotchWindow::unscaled_expanded_body_rect(const D2D1_RECT_F& body_rect) const {
    float s = expanded_content_scale();
    if (s >= 0.999f) return body_rect;
    D2D1_POINT_2F p = expanded_scale_pivot(body_rect);
    float inv = 1.0f / s;
    return D2D1::RectF(
        p.x + (body_rect.left - p.x) * inv,
        p.y + (body_rect.top - p.y) * inv,
        p.x + (body_rect.right - p.x) * inv,
        p.y + (body_rect.bottom - p.y) * inv
    );
}

void NotchWindow::map_expanded_hit_point(float& x_dip, float& y_dip) const {
    float s = expanded_content_scale();
    if (s >= 0.999f) return;
    D2D1_POINT_2F p = expanded_scale_pivot(last_body_rect_);
    float inv = 1.0f / s;
    x_dip = p.x + (x_dip - p.x) * inv;
    y_dip = p.y + (y_dip - p.y) * inv;
}

void NotchWindow::compute_active_expanded_dimensions(float& tw, float& th, float& trb, float& tre) const {
    compute_notch_expanded_dimensions(cfg_, tw, th, trb, tre);
    if (drag_over_ && !expanded_) {
        tw = std::min(tw, 430.0f);
        th = std::min(th, 172.0f);
        trb = 26.0f;
        tre = (cfg_.shape == NotchShape::Island || !cfg_.ears_enabled) ? 0.0f : 18.0f;
        return;
    }
    float s = expanded_content_scale();
    if (frame_state_.notif_active) {
        // 1:1 React App.tsx:5717 notif_center height (376px top / 400px bottom), scaled when Compact
        float base_h = is_bottom_notch_position(cfg_.position) ? 400.0f : 376.0f;
        th = std::round(base_h * s);
    } else if (!frame_state_.settings_active && frame_state_.current_tab_idx == 1 &&
               control_.active_submenu != NotchControlSubmenu::None) {
        float base_h = is_bottom_notch_position(cfg_.position) ? 424.0f : 390.0f;
        th = std::round(base_h * s);
    } else if (!frame_state_.settings_active && frame_state_.current_tab_idx == kNotchAiChatTabId && ai_chat_.tall_expanded) {
        float base_h = is_bottom_notch_position(cfg_.position) ? 412.0f : 388.0f;
        th = std::round(base_h * s);
    }
}

void NotchWindow::update_spring_targets(bool snap_immediately) {
    float tw = 224.0f, th = 32.0f, trb = 13.0f, tre = 12.0f;
    NotchIdleMode idle_mode = resolve_idle_mode();
    bool expand_surface = expanded_ || drag_over_;
    bool compact_active = (!expand_surface && idle_mode == NotchIdleMode::Compact);

    if (expand_surface) {
        compute_active_expanded_dimensions(tw, th, trb, tre);
    } else {
        compute_idle_mode_dimensions(
            idle_mode, cfg_, idle_, media_, idle_notif_, water_toast_, prayer_toast_,
            shared_ ? shared_->dwrite_factory() : nullptr,
            tw, th, trb, tre, &quick_capture_
        );
        if (idle_mode == NotchIdleMode::StandardIdle) {
            last_idle_measured_w_ = tw;
        }
    }

    // Tuck floating Island compact bar flush against the screen edge (inset = 0) so it never floats over browser tabs
    float target_inset = (cfg_.shape == NotchShape::Island && !compact_active)
        ? std::max(0.0f, cfg_.island_top_offset)
        : 0.0f;
    float target_compact = compact_active ? 1.0f : 0.0f;
    float target_drag_ov = drag_over_ ? 1.0f : 0.0f;
    if (snap_immediately) {
        anim_w_.snap(tw);
        anim_h_.snap(th);
        anim_rb_.snap(trb);
        anim_re_.snap(tre);
        anim_inset_.snap(target_inset);
        anim_expand_.snap(expand_surface ? 1.0f : 0.0f);
        anim_compact_.snap(target_compact);
        anim_drag_overlay_.snap(target_drag_ov);
    } else {
        // Avoid horizontal pill breathing on small lyric width shrinks, while expanding immediately for longer lines
        if (!expand_surface && idle_mode == NotchIdleMode::LyricsIdle && anim_expand_.position < 0.05f &&
            std::abs(anim_h_.position - th) < 2.0f && tw <= anim_w_.target && (anim_w_.target - tw) < 28.0f) {
            tw = anim_w_.target;
        }
        anim_w_.target = tw;
        anim_h_.target = th;
        anim_rb_.target = trb;
        anim_re_.target = tre;
        anim_inset_.target = target_inset;
        anim_expand_.target = expand_surface ? 1.0f : 0.0f;
        anim_compact_.target = target_compact;
        anim_drag_overlay_.target = target_drag_ov;
    }
}

void NotchWindow::ensure_vsync_thread() {
    if (vsync_thread_.joinable() || !hwnd_) return;
    auto st = std::make_shared<VsyncShared>();
    st->wake_event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    st->done_event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    st->target_hwnd = hwnd_;
    st->frame_interval_ms.store(frame_interval_ms_, std::memory_order_relaxed);
    if (!st->wake_event || !st->done_event) return;
    vsync_shared_ = st;
    vsync_thread_ = std::thread([st]() {
        while (!st->stop.load(std::memory_order_acquire)) {
            WaitForSingleObject(st->wake_event, INFINITE);
            if (st->stop.load(std::memory_order_acquire)) break;
            if (FAILED(DwmFlush())) {
                Sleep(std::max<DWORD>(4u, static_cast<DWORD>(st->frame_interval_ms.load(std::memory_order_relaxed))));
            }
            if (st->stop.load(std::memory_order_acquire)) break;
            if (st->active.load(std::memory_order_acquire)) {
                bool expected = false;
                if (st->posted.compare_exchange_strong(expected, true, std::memory_order_acq_rel)) {
                    PostMessageW(st->target_hwnd, kMsgNotchVsyncTick, 0, 0);
                }
            }
        }
        SetEvent(st->done_event);
    });
}

void NotchWindow::shutdown_vsync_thread() {
    auto st = std::move(vsync_shared_);
    if (st) {
        st->active.store(false, std::memory_order_release);
        st->stop.store(true, std::memory_order_release);
        if (st->wake_event) {
            SetEvent(st->wake_event);
        }
    }
    if (vsync_thread_.joinable()) {
        if (st && st->done_event && WaitForSingleObject(st->done_event, 120) == WAIT_OBJECT_0) {
            vsync_thread_.join();
        } else {
            // DwmFlush() can stall for seconds during HDMI display mode switches; detach safely via shared_ptr.
            vsync_thread_.detach();
        }
    }
}

void NotchWindow::start_anim_timer() {
    if (!hwnd_ || anim_timer_active_) return;
    QueryPerformanceCounter(&last_qpc_);
    has_last_qpc_ = true;
    anim_timer_active_ = true;
    ensure_vsync_thread();
    if (vsync_shared_ && vsync_shared_->wake_event) {
        vsync_shared_->frame_interval_ms.store(frame_interval_ms_, std::memory_order_relaxed);
        vsync_shared_->active.store(true, std::memory_order_release);
        SetEvent(vsync_shared_->wake_event);
    } else {
        SetTimer(hwnd_, kNotchAnimTimerId, frame_interval_ms_, nullptr);
    }
}

void NotchWindow::request_render() {
    if (anim_timer_active_) {
        render_pending_ = true; // Coalesce into next VSync animation frame
        return;
    }
    if (has_last_render_qpc_ && qpc_freq_.QuadPart > 0) {
        LARGE_INTEGER now_qpc{};
        QueryPerformanceCounter(&now_qpc);
        double elapsed_ms = static_cast<double>(now_qpc.QuadPart - last_render_qpc_.QuadPart) * 1000.0 /
                            static_cast<double>(qpc_freq_.QuadPart);
        if (elapsed_ms < static_cast<double>(frame_interval_ms_)) {
            render_pending_ = true;
            start_anim_timer();
            return;
        }
    }
    render_frame();
}

void NotchWindow::stop_anim_timer() {
    if (!hwnd_ || !anim_timer_active_) return;
    if (vsync_shared_) {
        vsync_shared_->active.store(false, std::memory_order_release);
        if (vsync_shared_->wake_event) {
            ResetEvent(vsync_shared_->wake_event);
        }
        vsync_shared_->posted.store(false, std::memory_order_release);
    }
    KillTimer(hwnd_, kNotchAnimTimerId);
    anim_timer_active_ = false;
    has_last_qpc_ = false;
}

void NotchWindow::tick_animation() {
    LARGE_INTEGER now_qpc{};
    QueryPerformanceCounter(&now_qpc);
    float dt = 0.008f;
    if (has_last_qpc_ && qpc_freq_.QuadPart > 0) {
        dt = static_cast<float>(static_cast<double>(now_qpc.QuadPart - last_qpc_.QuadPart) /
                                static_cast<double>(qpc_freq_.QuadPart));
    }
    last_qpc_ = now_qpc;
    has_last_qpc_ = true;
    dt = std::clamp(dt, 0.001f, 0.033f);

    uint64_t now = GetTickCount64();
    bool hud_expired = false;
    if (hud_.kind != NotchHudKind::None && now >= hud_.active_until_ms) {
        hud_.kind = NotchHudKind::None;
        hud_expired = true;
        update_spring_targets(false);
        if (!expanded_) {
            set_hit_region_for_state(false);
        }
    }

    if (bottom_nav_leave_at_ms_ > 0 && now >= bottom_nav_leave_at_ms_) {
        bottom_nav_leave_at_ms_ = 0;
        frame_state_.bottom_nav_hovered = false;
    }

    SpringParams sp = notch_spring_params_for_speed(cfg_.anim_speed);
    // Critically damped width spring for Idle Lyrics so pill resizes smoothly with ZERO horizontal overshoot/wobble
    bool idle_lyrics_resize = (!expanded_ && anim_expand_.position < 0.05f && resolve_idle_mode() == NotchIdleMode::LyricsIdle);
    SpringParams w_sp = idle_lyrics_resize ? SpringParams{ 220.0f, 31.0f, 1.0f } : sp;
    SpringParams nav_sp{ 270.0f, 30.0f, 0.72f };
    const float px_settle_eps = 0.45f / std::max(1.0f, dpr_);
    auto step_px_spring = [&](SpringValue& s, const SpringParams& params) -> bool {
        bool active = s.step(dt, params);
        // Settle sub-half-pixel tails cleanly so Normal/Bouncy springs never vibrate +/-1px across rounding boundaries
        if (active && std::abs(s.position - s.target) < px_settle_eps && std::abs(s.velocity) < 2.0f) {
            s.snap(s.target);
            return false;
        }
        return active;
    };
    bool moving = false;
    moving |= step_px_spring(anim_w_, w_sp);
    moving |= step_px_spring(anim_h_, sp);
    moving |= step_px_spring(anim_rb_, sp);
    moving |= step_px_spring(anim_re_, sp);
    moving |= step_px_spring(anim_inset_, sp);
    moving |= anim_expand_.step(dt, sp);
    moving |= anim_compact_.step(dt, sp);
    moving |= anim_drag_overlay_.step(dt, SpringParams{ 320.0f, 34.0f, 1.0f });
    if (drag_over_) {
        drag_overlay_bounce_sec_ += dt;
        moving = true;
    } else if (drag_opened_from_idle_ && !expanded_ && anim_expand_.position < 0.04f) {
        drag_opened_from_idle_ = false;
    }
    if (hud_.kind != NotchHudKind::None && now < hud_.active_until_ms) {
        float hud_target = hud_.muted ? 0.0f : static_cast<float>(hud_.level);
        if (std::abs(hud_target - hud_.display_level) > 0.08f) {
            float hud_k = 1.0f - std::exp(-dt * 28.0f);
            hud_.display_level += (hud_target - hud_.display_level) * hud_k;
            moving = true;
        } else if (hud_.display_level != hud_target) {
            hud_.display_level = hud_target;
            moving = true;
        }
    }
    if (idle_lyrics_resize) {
        if (idle_ov_inter_.lyric_fade_t < 1.0f) {
            idle_ov_inter_.lyric_fade_t = std::min(1.0f, idle_ov_inter_.lyric_fade_t + dt / 0.24f);
            moving = true;
        }
        if (idle_ov_inter_.idle_lyric_scroll_init &&
            idle_ov_inter_.idle_lyric_scroll.step(dt, SpringParams{ 180.0f, 27.0f, 1.0f })) {
            moving = true;
        }
    }
    if (!expanded_ && prayer_toast_.active && prayer_toast_.is_prayer_time &&
        resolve_idle_mode() == NotchIdleMode::PrayerToast) {
        static constexpr float kPrayerOrbitTargets[5] = { 0.24f, 0.50f, 0.72f, 0.86f, 0.76f };
        const int pidx = std::clamp(prayer_toast_.prayer_index, 0, 4);
        const float target_t = kPrayerOrbitTargets[pidx];
        const float drift_end_t = std::min(0.94f, target_t + 0.08f);
        constexpr float kSweepSec = 2.6f;
        constexpr float kTotalSec = 12.6f;
        if (prayer_toast_.orbit_elapsed_sec < kTotalSec && prayer_toast_.orbit_t < drift_end_t - 0.0005f) {
            prayer_toast_.orbit_elapsed_sec = std::min(kTotalSec, prayer_toast_.orbit_elapsed_sec + dt);
            if (prayer_toast_.orbit_elapsed_sec <= kSweepSec) {
                float u = std::clamp(prayer_toast_.orbit_elapsed_sec / kSweepSec, 0.0f, 1.0f);
                float ease = 1.0f - (1.0f - u) * (1.0f - u) * (1.0f - u);
                prayer_toast_.orbit_t = 0.04f + (target_t - 0.04f) * ease;
            } else {
                float du = std::clamp((prayer_toast_.orbit_elapsed_sec - kSweepSec) / (kTotalSec - kSweepSec), 0.0f, 1.0f);
                prayer_toast_.orbit_t = target_t + (drift_end_t - target_t) * du;
            }
            moving = true;
        }
    }
    anim_bottom_nav_.target = frame_state_.bottom_nav_hovered ? 1.0f : 0.0f;
    moving |= anim_bottom_nav_.step(dt, nav_sp);
    moving |= anim_tab_slide_.step(dt, sp);
    if (tab_trans_valid_ && tab_trans_t_ < 1.0f) {
        tab_trans_t_ = std::min(1.0f, tab_trans_t_ + dt / 0.21f);
        moving = true;
        if (tab_trans_t_ >= 1.0f) {
            tab_trans_valid_ = false;
            tab_prev_bmp_ = nullptr;
        }
    }
    frame_state_.bottom_nav_morph = std::clamp(anim_bottom_nav_.position, 0.0f, 1.0f);

    // Smooth horizontal scroll interpolation for Mini Notes & Drop Shelf
    float scroll_k = std::min(1.0f, dt * 16.0f);
    if (!notes_inter_.dragging_row && std::abs(notes_.scroll_target_x - notes_.scroll_x) > 0.4f) {
        notes_.scroll_x += (notes_.scroll_target_x - notes_.scroll_x) * scroll_k;
        moving = true;
    } else if (!notes_inter_.dragging_row) {
        notes_.scroll_x = notes_.scroll_target_x;
    }
    if (!shelf_inter_.dragging_row && std::abs(shelf_.scroll_target_x - shelf_.scroll_x) > 0.4f) {
        shelf_.scroll_x += (shelf_.scroll_target_x - shelf_.scroll_x) * scroll_k;
        moving = true;
    } else if (!shelf_inter_.dragging_row) {
        shelf_.scroll_x = shelf_.scroll_target_x;
    }
    if (std::abs(clip_.scroll_target_y - clip_.scroll_y) > 0.4f) {
        clip_.scroll_y += (clip_.scroll_target_y - clip_.scroll_y) * scroll_k;
        moving = true;
    } else {
        clip_.scroll_y = clip_.scroll_target_y;
    }
    if (std::abs(settings_.scroll_target_y - settings_.scroll_y) > 0.4f) {
        settings_.scroll_y += (settings_.scroll_target_y - settings_.scroll_y) * scroll_k;
        moving = true;
    } else {
        settings_.scroll_y = settings_.scroll_target_y;
    }
    if (std::abs(ai_chat_.scroll_target_y - ai_chat_.scroll_y) > 0.4f) {
        ai_chat_.scroll_y += (ai_chat_.scroll_target_y - ai_chat_.scroll_y) * scroll_k;
        moving = true;
    } else {
        ai_chat_.scroll_y = ai_chat_.scroll_target_y;
    }
    if (expanded_ && !frame_state_.notif_active && !frame_state_.settings_active &&
        frame_state_.current_tab_idx == kNotchAiChatTabId &&
        ai_chat_.is_streaming && !ai_chat_.messages.empty() && ai_chat_.messages.back().content.empty()) {
        moving = true;
    }

    if (expand_morph_in_flight_ && expanded_ && !drag_over_) {
        const bool e_done = std::abs(1.0f - anim_expand_.position) < 0.008f && std::abs(anim_expand_.velocity) < 0.05f;
        const bool w_done = std::abs(anim_w_.target - anim_w_.position) < 0.5f && std::abs(anim_w_.velocity) < 2.0f;
        const bool h_done = std::abs(anim_h_.target - anim_h_.position) < 0.5f && std::abs(anim_h_.velocity) < 2.0f;
        if (e_done && w_done && h_done) {
            expand_morph_in_flight_ = false;
        }
    }
    bool should_render = moving || render_pending_ || hud_expired;
    render_pending_ = false;
    if (should_render) {
        render_frame();
    }

    bool nav_leave_pending = (bottom_nav_leave_at_ms_ > 0 && now < bottom_nav_leave_at_ms_);
    if (!moving && !nav_leave_pending) {
        stop_anim_timer();
        // Snap final settled frame once to exact physical pixels
        render_frame();
        // Update click-through hit region ONCE after spring settles (zero DWM stalls during morph)
        set_hit_region_for_state(expanded_ || drag_over_);
    }
}

bool NotchWindow::refresh_clock_if_needed() {
    SYSTEMTIME st{};
    GetLocalTime(&st);
    char buf[16]{};
    std::snprintf(buf, sizeof(buf), "%02d:%02d", st.wHour, st.wMinute);
    std::string new_time = buf;

    static const char* kDaysId[7] = { "Min", "Sen", "Sel", "Rab", "Kam", "Jum", "Sab" };
    static const char* kDaysEn[7] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
    std::string new_day_label = (is_id_ui() ? kDaysId : kDaysEn)[st.wDayOfWeek % 7];
    char day_buf[8]{};
    std::snprintf(day_buf, sizeof(day_buf), "%02d", st.wDay);
    std::string new_day_num = day_buf;

    int new_bat = idle_.battery_percent;
    bool new_chg = idle_.battery_charging;
    SYSTEM_POWER_STATUS sps{};
    if (GetSystemPowerStatus(&sps) && sps.BatteryLifePercent <= 100) {
        new_bat = sps.BatteryLifePercent;
        new_chg = (sps.ACLineStatus == 1);
    }

    bool changed = (new_time != idle_.time_text) ||
                   (new_day_label != idle_.date_label) ||
                   (new_day_num != idle_.date_num) ||
                   (new_bat != idle_.battery_percent) ||
                   (new_chg != idle_.battery_charging);
    if (changed) {
        idle_.time_text = std::move(new_time);
        idle_.date_label = std::move(new_day_label);
        idle_.date_num = std::move(new_day_num);
        idle_.battery_percent = new_bat;
        idle_.battery_charging = new_chg;
    }
    return changed;
}

bool NotchWindow::is_geometry_animating() const {
    const auto moving_spring = [](const SpringValue& s) {
        return std::abs(s.position - s.target) > 0.05f || std::abs(s.velocity) > 0.05f;
    };
    return moving_spring(anim_w_) || moving_spring(anim_h_) || moving_spring(anim_rb_) ||
           moving_spring(anim_re_) || moving_spring(anim_inset_) || moving_spring(anim_expand_) ||
           moving_spring(anim_compact_) || moving_spring(anim_bottom_nav_) || moving_spring(anim_drag_overlay_);
}

RECT NotchWindow::compute_hit_rect_px(
    float body_x,
    float body_y,
    float body_w,
    float body_h,
    float re,
    float extra_pad_dip
) const {
    const LONG max_w = static_cast<LONG>((surface_px_w_ > 0) ? surface_px_w_ : static_cast<int>(std::ceil(canvas_w_dip_ * dpr_)));
    const LONG max_h = static_cast<LONG>((surface_px_h_ > 0) ? surface_px_h_ : static_cast<int>(std::ceil(canvas_h_dip_ * dpr_)));
    const bool is_side = is_side_center_notch_position(cfg_.position);
    const LONG pad_x = static_cast<LONG>(std::ceil((is_side ? extra_pad_dip : (re + extra_pad_dip)) * dpr_));
    const LONG pad_y = static_cast<LONG>(std::ceil((is_side ? (re + extra_pad_dip) : extra_pad_dip) * dpr_));
    RECT rc{};
    rc.left = std::clamp(static_cast<LONG>(std::floor(body_x * dpr_)) - pad_x, 0L, std::max(0L, max_w - 1L));
    rc.top = std::clamp(static_cast<LONG>(std::floor(body_y * dpr_)) - pad_y, 0L, std::max(0L, max_h - 1L));
    rc.right = std::clamp(static_cast<LONG>(std::ceil((body_x + body_w) * dpr_)) + pad_x, rc.left + 1L, std::max(1L, max_w));
    rc.bottom = std::clamp(static_cast<LONG>(std::ceil((body_y + body_h) * dpr_)) + pad_y, rc.top + 1L, std::max(1L, max_h));
    return rc;
}

void NotchWindow::apply_hit_region_rect(const RECT& next_rc) {
    if (!hwnd_ || EqualRect(&next_rc, &last_rgn_rect_)) {
        return;
    }
    last_rgn_rect_ = next_rc;
    HRGN rgn = CreateRectRgn(
        next_rc.left,
        next_rc.top,
        std::max(next_rc.left + 1L, next_rc.right),
        std::max(next_rc.top + 1L, next_rc.bottom)
    );
    if (rgn && SetWindowRgn(hwnd_, rgn, FALSE) == 0) {
        DeleteObject(rgn);
    }
}

void NotchWindow::ensure_hit_region_covers_px(const RECT& needed_rc) {
    if (!hwnd_) return;
    const bool has_rgn = (last_rgn_rect_.right > last_rgn_rect_.left && last_rgn_rect_.bottom > last_rgn_rect_.top);
    if (has_rgn &&
        needed_rc.left >= last_rgn_rect_.left &&
        needed_rc.top >= last_rgn_rect_.top &&
        needed_rc.right <= last_rgn_rect_.right &&
        needed_rc.bottom <= last_rgn_rect_.bottom) {
        return;
    }
    const LONG max_w = static_cast<LONG>((surface_px_w_ > 0) ? surface_px_w_ : static_cast<int>(std::ceil(canvas_w_dip_ * dpr_)));
    const LONG max_h = static_cast<LONG>((surface_px_h_ > 0) ? surface_px_h_ : static_cast<int>(std::ceil(canvas_h_dip_ * dpr_)));
    const LONG headroom = static_cast<LONG>(std::ceil(6.0f * dpr_));
    RECT expanded_rc{};
    expanded_rc.left = std::max(0L, needed_rc.left - headroom);
    expanded_rc.top = std::max(0L, needed_rc.top - headroom);
    expanded_rc.right = std::min(std::max(1L, max_w), needed_rc.right + headroom);
    expanded_rc.bottom = std::min(std::max(1L, max_h), needed_rc.bottom + headroom);
    if (has_rgn) {
        expanded_rc.left = std::min(expanded_rc.left, last_rgn_rect_.left);
        expanded_rc.top = std::min(expanded_rc.top, last_rgn_rect_.top);
        expanded_rc.right = std::max(expanded_rc.right, last_rgn_rect_.right);
        expanded_rc.bottom = std::max(expanded_rc.bottom, last_rgn_rect_.bottom);
    }
    apply_hit_region_rect(expanded_rc);
}

void NotchWindow::set_hit_region_for_state(bool expanded_box) {
    if (drag_over_) {
        expanded_box = true;
    }
    float tw = 224.0f, th = 32.0f, trb = 13.0f, tre = 12.0f;
    NotchIdleMode idle_mode = NotchIdleMode::StandardIdle;
    if (expanded_box) {
        compute_active_expanded_dimensions(tw, th, trb, tre);
        if (!frame_state_.hide_page_dots && (frame_state_.bottom_nav_hovered || frame_state_.bottom_nav_morph > 0.02f)) {
            th += kNotchNavbarExpandHeight * expanded_content_scale();
        }
    } else {
        idle_mode = resolve_idle_mode();
        compute_idle_mode_dimensions(
            idle_mode, cfg_, idle_, media_, idle_notif_, water_toast_, prayer_toast_,
            shared_ ? shared_->dwrite_factory() : nullptr,
            tw, th, trb, tre, &quick_capture_
        );
        if (idle_mode == NotchIdleMode::StandardIdle) {
            last_idle_measured_w_ = tw;
        }
    }

    const bool will_grow = (tw > anim_w_.position + 0.5f) || (th > anim_h_.position + last_nav_extra_h_ + 0.5f);
    const bool will_shrink_compact = (!expanded_box && idle_mode == NotchIdleMode::Compact &&
        (anim_w_.position > tw + 0.5f || anim_h_.position > th + 0.5f));
    const bool animating = anim_timer_active_ || is_geometry_animating() || will_grow || will_shrink_compact;

    if (!animating && !expanded_box && idle_mode != NotchIdleMode::Compact) {
        // Preserve settled hysteresis width (e.g. LyricsIdle avoiding micro-shrink jitter)
        tw = std::max(tw, anim_w_.position);
        th = std::max(th, anim_h_.position);
    }

    auto make_target_rect = [&](float w, float h, float re, bool compact_flush, float pad_dip) -> RECT {
        NotchConfig pos_cfg = cfg_;
        if (compact_flush) {
            pos_cfg.island_top_offset = 0.0f;
        }
        float bx = 0.0f, by = 0.0f;
        compute_notch_body_origin_in_canvas(pos_cfg, canvas_w_dip_, canvas_h_dip_, w, h, bx, by);
        if (expanded_box && cfg_.shape == NotchShape::Island) {
            // Bridge Floating Island bezel gap back to the screen edge so edge-hover and drag-drop never oscillate
            float bridge_x = bx, bridge_y = by, bridge_w = w, bridge_h = h;
            if (is_top_notch_position(cfg_.position)) {
                bridge_h += bridge_y;
                bridge_y = 0.0f;
            } else if (is_bottom_notch_position(cfg_.position)) {
                bridge_h = std::max(bridge_h, canvas_h_dip_ - bridge_y);
            } else if (cfg_.position == NotchPosition::Left) {
                bridge_w += bridge_x;
                bridge_x = 0.0f;
            } else if (cfg_.position == NotchPosition::Right) {
                bridge_w = std::max(bridge_w, canvas_w_dip_ - bridge_x);
            }
            return compute_hit_rect_px(bridge_x, bridge_y, bridge_w, bridge_h, re, pad_dip);
        }
        if (compact_flush) {
            // Keep compact hit region strictly flush to the slim edge bar (zero overhang into browser tabs)
            const int max_w = (surface_px_w_ > 0) ? surface_px_w_ : static_cast<int>(std::ceil(canvas_w_dip_ * dpr_));
            const int max_h = (surface_px_h_ > 0) ? surface_px_h_ : static_cast<int>(std::ceil(canvas_h_dip_ * dpr_));
            const bool is_side = is_side_center_notch_position(cfg_.position);
            const int pad_x = static_cast<int>(std::ceil((is_side ? 1.0f : (re + 2.0f)) * dpr_));
            const int pad_y = static_cast<int>(std::ceil((is_side ? (re + 2.0f) : 1.0f) * dpr_));
            RECT rc{};
            rc.left = std::max(0, static_cast<int>(std::floor(bx * dpr_)) - pad_x);
            rc.top = std::max(0, static_cast<int>(std::floor(by * dpr_)) - pad_y);
            rc.right = std::min(std::max(1, max_w), static_cast<int>(std::ceil((bx + w) * dpr_)) + pad_x);
            rc.bottom = std::min(std::max(1, max_h), static_cast<int>(std::ceil((by + h) * dpr_)) + pad_y);
            return rc;
        }
        return compute_hit_rect_px(bx, by, w, h, re, pad_dip);
    };

    const bool compact_flush = (!expanded_box && idle_mode == NotchIdleMode::Compact);
    if (!animating) {
        apply_hit_region_rect(make_target_rect(tw, th, tre, compact_flush, 4.0f));
        return;
    }

    // While animating, expand once to cover current geometry, target geometry, and spring overshoot (never clip mid-morph)
    const float ov = (cfg_.anim_speed == NotchAnimSpeed::Bouncy) ? 0.14f
        : ((cfg_.anim_speed == NotchAnimSpeed::Normal) ? 0.04f : 0.0f);
    const RECT target_rc = make_target_rect(
        tw * (1.0f + ov),
        th * (1.0f + ov),
        std::max(tre, anim_re_.position),
        false,
        6.0f
    );
    const float cur_w = std::max(6.0f, anim_w_.position);
    const float cur_h = std::max(6.0f, anim_h_.position + last_nav_extra_h_);
    const float cur_re = std::max(0.0f, anim_re_.position);
    NotchConfig cur_pos_cfg = cfg_;
    cur_pos_cfg.island_top_offset = std::max(0.0f, anim_inset_.position);
    if (cur_pos_cfg.island_top_offset > 0.02f) cur_pos_cfg.shape = NotchShape::Island;
    float cur_bx = 0.0f, cur_by = 0.0f;
    compute_notch_body_origin_in_canvas(cur_pos_cfg, canvas_w_dip_, canvas_h_dip_, cur_w, cur_h, cur_bx, cur_by);
    const RECT cur_rc = compute_hit_rect_px(cur_bx, cur_by, cur_w, cur_h, cur_re, 6.0f);

    RECT union_rc{};
    union_rc.left = std::min(target_rc.left, cur_rc.left);
    union_rc.top = std::min(target_rc.top, cur_rc.top);
    union_rc.right = std::max(target_rc.right, cur_rc.right);
    union_rc.bottom = std::max(target_rc.bottom, cur_rc.bottom);
    ensure_hit_region_covers_px(union_rc);
}

void NotchWindow::update_hit_region(float body_x, float body_y, float body_w, float body_h, float re) {
    apply_hit_region_rect(compute_hit_rect_px(body_x, body_y, body_w, body_h, re, 4.0f));
}

bool NotchWindow::is_cursor_at_compact_edge(float cx_dip, float cy_dip) const {
    constexpr float kEdgeTouchDip = 2.0f;
    if (is_side_center_notch_position(cfg_.position)) {
        if (cy_dip < last_body_rect_.top - 3.0f || cy_dip > last_body_rect_.bottom + 3.0f) return false;
        if (cfg_.position == NotchPosition::Left) return cx_dip <= kEdgeTouchDip;
        return cx_dip >= (canvas_w_dip_ - kEdgeTouchDip);
    }
    if (cx_dip < last_body_rect_.left - 3.0f || cx_dip > last_body_rect_.right + 3.0f) return false;
    if (is_bottom_notch_position(cfg_.position)) {
        return cy_dip >= (canvas_h_dip_ - kEdgeTouchDip);
    }
    return cy_dip <= kEdgeTouchDip;
}

bool NotchWindow::has_focused_text_input() const {
    const bool tab_visible = !frame_state_.notif_active && !frame_state_.settings_active;
    return is_quick_capture_active() ||
           (frame_state_.settings_active && (settings_.surface_picker.hex_focused || settings_.text_picker.hex_focused || settings_.weather_search_focused)) ||
           (tab_visible && frame_state_.current_tab_idx == 2 && (todo_.composer_open || todo_.editing_task_id >= 0)) ||
           (tab_visible && frame_state_.current_tab_idx == 7 && notes_.focused_field != NotchNoteEditField::None) ||
           (tab_visible && frame_state_.current_tab_idx == 8 && clip_.search_focused) ||
           (tab_visible && frame_state_.current_tab_idx == 10 && prayer_.search_focused) ||
           (tab_visible && frame_state_.current_tab_idx == kNotchAiChatTabId && ai_chat_.input_focused);
}

void NotchWindow::focus_notch_text_input() {
    if (!hwnd_) return;
    set_quick_capture_activatable(true);
    if (!SetForegroundWindow(hwnd_)) {
        HWND fg = GetForegroundWindow();
        DWORD fg_tid = fg ? GetWindowThreadProcessId(fg, nullptr) : 0;
        DWORD cur_tid = GetCurrentThreadId();
        bool attached = (fg_tid != 0 && fg_tid != cur_tid && AttachThreadInput(cur_tid, fg_tid, TRUE) != FALSE);
        BringWindowToTop(hwnd_);
        SetForegroundWindow(hwnd_);
        SetFocus(hwnd_);
        if (attached) {
            AttachThreadInput(cur_tid, fg_tid, FALSE);
        }
    } else {
        SetFocus(hwnd_);
    }
}

void NotchWindow::release_notch_text_input_if_unfocused() {
    if (!has_focused_text_input()) {
        set_quick_capture_activatable(false);
    }
}

std::string NotchWindow::read_os_clipboard_utf8() const {
    if (!hwnd_ || !OpenClipboard(hwnd_)) return {};
    std::string out;
    if (HANDLE hdata = GetClipboardData(CF_UNICODETEXT)) {
        if (const wchar_t* wstr = static_cast<const wchar_t*>(GlobalLock(hdata))) {
            int wlen = static_cast<int>(std::wcslen(wstr));
            if (wlen > 0) {
                int n = WideCharToMultiByte(CP_UTF8, 0, wstr, wlen, nullptr, 0, nullptr, nullptr);
                if (n > 0) {
                    out.assign(static_cast<size_t>(n), '\0');
                    int written = WideCharToMultiByte(CP_UTF8, 0, wstr, wlen, out.data(), n, nullptr, nullptr);
                    if (written > 0) out.resize(static_cast<size_t>(written));
                    else out.clear();
                }
            }
            GlobalUnlock(hdata);
        }
    }
    CloseClipboard();
    return out;
}

void NotchWindow::set_ai_chat_tall_expanded(bool tall) {
    if (ai_chat_.tall_expanded == tall) return;
    ai_chat_.tall_expanded = tall;
    if (expanded_ && !frame_state_.notif_active && !frame_state_.settings_active &&
        frame_state_.current_tab_idx == kNotchAiChatTabId) {
        set_hit_region_for_state(true);
        update_spring_targets(false);
        if (shared_) {
            float max_s = ai_chat_compute_max_scroll_y(shared_->dwrite_factory(), ai_chat_expanded_content_rect(), ai_chat_);
            if (ai_chat_.auto_follow_bottom) {
                ai_chat_.scroll_target_y = max_s;
            } else {
                ai_chat_.scroll_target_y = std::clamp(ai_chat_.scroll_target_y, 0.0f, max_s);
                ai_chat_.scroll_y = std::clamp(ai_chat_.scroll_y, 0.0f, max_s);
            }
        }
        start_anim_timer();
    }
}

void NotchWindow::send_ai_chat_prompt() {
    std::string prompt = ai_chat_.input_text;
    while (!prompt.empty() && std::isspace(static_cast<unsigned char>(prompt.front()))) prompt.erase(prompt.begin());
    while (!prompt.empty() && std::isspace(static_cast<unsigned char>(prompt.back()))) prompt.pop_back();
    if (prompt.empty() && ai_chat_.attached_clipboard.empty()) return;

    JsonObject payload;
    if (!ai_chat_.attached_clipboard.empty()) {
        payload["clipboardContext"] = ai_chat_.attached_clipboard;
    }
    emit_action("ai_chat_send", "", prompt, 0.0, false, 0, JsonValue(std::move(payload)));
    set_ai_chat_tall_expanded(true);
    ai_chat_.input_text.clear();
    ai_chat_.input_cursor = 0;
    ai_chat_.input_all_selected = false;
    ai_chat_.input_focused = false;
    ai_chat_.attached_clipboard.clear();
    ai_chat_.error_banner.clear();
    ai_chat_.model_dropdown_open = false;
    ai_chat_.history_open = false;
    ai_chat_.auto_follow_bottom = true;
    ai_chat_.is_streaming = true;
    idle_.ai_thinking = true;
    ai_has_unread_reply_ = false;
    ai_chat_.caret_anchor_ms = GetTickCount64();
    release_notch_text_input_if_unfocused();
    ensure_media_timer_state();
    start_anim_timer();
    render_frame();
}

void NotchWindow::reset_pointer_drag_state() {
    pan_active_ = false;
    notes_inter_.dragging_row = false;
    notes_inter_.has_dragged = false;
    shelf_inter_.dragging_row = false;
    shelf_inter_.dragging_file_pending = false;
    shelf_inter_.drag_selected_group = false;
    shelf_inter_.drag_file_id = -1;
    shelf_inter_.has_dragged = false;
    media_inter_.is_seeking = false;
    media_inter_.is_dragging_volume = false;
    control_inter_.dragging_brightness = false;
    control_inter_.dragging_volume = false;
    mixer_inter_.dragging_master = false;
    mixer_inter_.dragging_output_slider = false;
    mixer_inter_.dragging_app_index = -1;
    prayer_inter_.dragging_volume = false;
    settings_inter_.dragging = NotchSettingsSlider::None;
    if (hwnd_ && GetCapture() == hwnd_) {
        ReleaseCapture();
    }
}

void NotchWindow::on_file_drag_enter() {
    if (is_shelf_dragging_out_) return;
    if (drag_over_) return;
    if (!expanded_) {
        drag_opened_from_idle_ = true;
    }
    drag_over_ = true;
    shelf_.is_drag_over = true;
    drag_overlay_bounce_sec_ = 0.0f;
    cancel_auto_collapse();
    if (compact_hover_timer_active_ && hwnd_) {
        KillTimer(hwnd_, kNotchCompactHoverTimerId);
        compact_hover_timer_active_ = false;
    }
    if (!expanded_ && is_quick_capture_active()) {
        quick_capture_ = NotchQuickCaptureState{};
        quick_capture_inter_ = NotchQuickCaptureInteraction{};
        set_quick_capture_activatable(false);
    }
    set_hit_region_for_state(true);
    update_spring_targets(false);
    start_anim_timer();
    if (qpc_freq_.QuadPart > 0) {
        LARGE_INTEGER now_qpc{};
        QueryPerformanceCounter(&now_qpc);
        double first_step_s = std::clamp(static_cast<double>(frame_interval_ms_) / 1000.0, 0.006, 0.016);
        last_qpc_.QuadPart = now_qpc.QuadPart - static_cast<LONGLONG>(first_step_s * static_cast<double>(qpc_freq_.QuadPart));
        has_last_qpc_ = true;
    }
    tick_animation();
}

void NotchWindow::on_file_drag_leave() {
    if (!drag_over_) return;
    drag_over_ = false;
    shelf_.is_drag_over = false;
    update_spring_targets(false);
    start_anim_timer();
}

void NotchWindow::on_file_drop(std::vector<std::string> paths) {
    drag_over_ = false;
    shelf_.is_drag_over = false;

    auto to_lower_ascii = [](std::string s) {
        for (char& ch : s) {
            if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
        }
        return s;
    };

    int added = 0;
    for (const auto& p : paths) {
        if (p.empty()) continue;
        std::string low = to_lower_ascii(p);
        bool is_outgoing = false;
        for (const auto& out_p : outgoing_shelf_paths_) {
            if (out_p == low) { is_outgoing = true; break; }
        }
        if (is_outgoing) continue;
        shelf_add_file_path(shelf_, p);
        ++added;
    }

    if (added == 0) {
        update_spring_targets(false);
        start_anim_timer();
        return;
    }

    control_.stashed_files_count = static_cast<int>(shelf_.files.size());
    idle_.shelf_count = static_cast<int>(shelf_.files.size());
    sync_store_section_to_host("shelf");
    shelf_.show_settings = false;
    clear_shelf_transfer_state();
    cancel_auto_collapse();

    bool was_expanded = expanded_;
    drag_opened_from_idle_ = false;
    if (!was_expanded) {
        frame_state_.notif_active = false;
        frame_state_.settings_active = false;
        frame_state_.current_tab_idx = 4;
        set_active_tab_flags_only();
        frame_state_.title = notch_tab_title(4);
        frame_state_.unread_notifs = notif_unread_count(notifs_);
        sync_frame_visibility();
        set_expanded(true);
    } else {
        set_active_tab(4);
        if (frame_state_.current_tab_idx != 4) {
            frame_state_.notif_active = false;
            frame_state_.settings_active = false;
            frame_state_.current_tab_idx = 4;
            set_active_tab_flags_only();
            frame_state_.title = notch_tab_title(4);
            sync_frame_visibility();
        }
    }
    expanded_opened_at_ms_ = GetTickCount64();
    outside_mouse_was_down_ = false;
    update_spring_targets(false);
    start_anim_timer();
    render_frame();
}

void NotchWindow::begin_shelf_file_drag_out(bool selected_group, int file_id) {
    shelf_inter_.dragging_file_pending = false;
    shelf_inter_.dragging_row = false;
    shelf_inter_.drag_selected_group = false;
    shelf_inter_.drag_file_id = -1;
    shelf_inter_.has_dragged = false;
    if (hwnd_ && GetCapture() == hwnd_) {
        ReleaseCapture();
    }

    std::vector<int> dragged_ids;
    std::vector<std::string> paths;
    bool use_selected = selected_group;
    if (!use_selected) {
        bool target_is_selected = false;
        for (const auto& f : shelf_.files) {
            if (f.id == file_id) { target_is_selected = f.selected; break; }
        }
        if (target_is_selected && shelf_selected_count(shelf_) > 1) {
            use_selected = true;
        }
    }
    for (const auto& f : shelf_.files) {
        bool match = use_selected ? f.selected : (f.id == file_id);
        if (match && !f.path.empty()) {
            dragged_ids.push_back(f.id);
            paths.push_back(f.path);
        }
    }
    if (paths.empty()) return;

    is_shelf_dragging_out_ = true;
    outgoing_shelf_paths_.clear();
    for (std::string p : paths) {
        for (char& ch : p) {
            if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
        }
        outgoing_shelf_paths_.push_back(std::move(p));
    }
    cancel_auto_collapse();

    // 1:1 main set_shelf_drag(true): make Notch click-through so files drop cleanly onto windows behind it
    LONG_PTR prev_ex = hwnd_ ? GetWindowLongPtrW(hwnd_, GWL_EXSTYLE) : 0;
    if (hwnd_) {
        SetWindowLongPtrW(hwnd_, GWL_EXSTYLE, prev_ex | WS_EX_TRANSPARENT);
    }

    DWORD drop_effect = start_native_file_drag_out(paths);

    if (hwnd_) {
        SetWindowLongPtrW(hwnd_, GWL_EXSTYLE, prev_ex);
        ensure_topmost_if_needed();
    }

    is_shelf_dragging_out_ = false;
    outgoing_shelf_paths_.clear();
    expanded_opened_at_ms_ = GetTickCount64();
    outside_mouse_was_down_ = false;

    if (drop_effect != DROPEFFECT_NONE && shelf_.settings.auto_remove_on_drop) {
        for (int id : dragged_ids) {
            shelf_remove_file(shelf_, id);
        }
        control_.stashed_files_count = static_cast<int>(shelf_.files.size());
        idle_.shelf_count = static_cast<int>(shelf_.files.size());
        sync_store_section_to_host("shelf");
    }
    render_frame();
}

void NotchWindow::ensure_topmost_if_needed() {
    if (!hwnd_ || !IsWindowVisible(hwnd_)) return;
    // Skip re-asserting topmost if a fullscreen app is covering our monitor
    HWND fg = GetForegroundWindow();
    if (fg && fg != hwnd_ && fg != GetDesktopWindow() && fg != GetShellWindow()) {
        RECT fr{};
        if (GetWindowRect(fg, &fr)) {
            if (fr.left <= mon_.bounds.left && fr.top <= mon_.bounds.top &&
                fr.right >= mon_.bounds.right && fr.bottom >= mon_.bounds.bottom) {
                wchar_t cls[64]{};
                int len = GetClassNameW(fg, cls, 64);
                std::wstring cname(cls, static_cast<size_t>(std::max(0, len)));
                if (cname != L"Progman" && cname != L"WorkerW" && cname != L"Shell_TrayWnd") {
                    return;
                }
            }
        }
    }
    RECT win_rc{};
    if (!GetWindowRect(hwnd_, &win_rc)) return;
    RECT own_rc = win_rc;
    if (last_body_rect_.right > last_body_rect_.left && last_body_rect_.bottom > last_body_rect_.top) {
        own_rc.left = win_rc.left + static_cast<LONG>(std::floor(last_body_rect_.left * dpr_));
        own_rc.top = win_rc.top + static_cast<LONG>(std::floor(last_body_rect_.top * dpr_));
        own_rc.right = win_rc.left + static_cast<LONG>(std::ceil(last_body_rect_.right * dpr_));
        own_rc.bottom = win_rc.top + static_cast<LONG>(std::ceil(last_body_rect_.bottom * dpr_));
    }
    const DWORD self_pid = GetCurrentProcessId();
    HWND prev = GetWindow(hwnd_, GW_HWNDPREV);
    while (prev) {
        if (IsWindowVisible(prev) && (GetWindowLongPtrW(prev, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0) {
            DWORD prev_pid = 0;
            GetWindowThreadProcessId(prev, &prev_pid);
            if (prev_pid != self_pid) {
                RECT prc{};
                RECT inter{};
                if (GetWindowRect(prev, &prc) && IntersectRect(&inter, &own_rc, &prc)) {
                    SetWindowPos(hwnd_, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
                    break;
                }
            }
        }
        prev = GetWindow(prev, GW_HWNDPREV);
    }
}

void NotchWindow::refresh_os_light_theme() {
    DWORD val = 0;
    DWORD sz = sizeof(val);
    if (RegGetValueW(HKEY_CURRENT_USER,
            L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
            L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &val, &sz) == ERROR_SUCCESS) {
        cached_os_light_theme_ = (val != 0);
    } else {
        cached_os_light_theme_ = false;
    }
}

bool NotchWindow::resolve_is_light() const {
    if (cfg_.theme_mode == NotchThemeMode::Light) return true;
    if (backdrop_luma_.is_bright()) return true;
    if (cfg_.theme_mode == NotchThemeMode::Dark) return false;
    return cached_os_light_theme_;
}

void NotchWindow::refresh_backdrop_luma() {
    const bool translucent = cfg_.surface_mode != NotchSurfaceMode::Solid || cfg_.opacity < 0.96f;
    const bool adapt = !demo_mode_ && translucent && cfg_.theme_mode != NotchThemeMode::Light
        && hwnd_ && IsWindowVisible(hwnd_);
    bool flipped = false;
    if (!adapt) {
        flipped = backdrop_luma_.clear();
    } else {
        const RECT body{
            win_screen_x_ + static_cast<LONG>(std::floor(last_body_rect_.left * dpr_)),
            win_screen_y_ + static_cast<LONG>(std::floor(last_body_rect_.top * dpr_)),
            win_screen_x_ + static_cast<LONG>(std::ceil(last_body_rect_.right * dpr_)),
            win_screen_y_ + static_cast<LONG>(std::ceil(last_body_rect_.bottom * dpr_))
        };
        const RECT bounds{ mon_.bounds.left, mon_.bounds.top, mon_.bounds.right, mon_.bounds.bottom };
        if (body.right - body.left < 4 || bounds.right <= bounds.left) return;
        flipped = backdrop_luma_.update(body, bounds);
    }
    if (flipped) {
        has_cached_clip_ = false;
        render_frame();
    }
}

void NotchWindow::ensure_render_surfaces(int px_w, int px_h) {
    if (!shared_ || !shared_->is_ready()) return;
    if (drawing_surface_ && surface_px_w_ == px_w && surface_px_h_ == px_h && offscreen_bmp_) {
        return;
    }

    drawing_surface_ = shared_->graphics_device().CreateDrawingSurface(
        { static_cast<float>(px_w), static_cast<float>(px_h) },
        wgd::DirectXPixelFormat::B8G8R8A8UIntNormalized,
        wgd::DirectXAlphaMode::Premultiplied
    );
    surface_brush_ = shared_->compositor().CreateSurfaceBrush(drawing_surface_);
    surface_brush_.Stretch(wuc::CompositionStretch::Fill);
    if (content_visual_) content_visual_.Brush(surface_brush_);

    offscreen_bmp_ = nullptr;
    tab_prev_bmp_ = nullptr;
    tab_trans_valid_ = false;
    if (!offscreen_dc_ && shared_->d2d_device()) {
        shared_->d2d_device()->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, offscreen_dc_.put());
    }
    if (offscreen_dc_) {
        D2D1_BITMAP_PROPERTIES1 bp{};
        bp.pixelFormat = D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED);
        bp.dpiX = 96.0f * dpr_;
        bp.dpiY = 96.0f * dpr_;
        bp.bitmapOptions = D2D1_BITMAP_OPTIONS_TARGET;
        offscreen_dc_->CreateBitmap(D2D1::SizeU(static_cast<UINT32>(px_w), static_cast<UINT32>(px_h)), nullptr, 0, bp, offscreen_bmp_.put());
    }

    surface_px_w_ = px_w;
    surface_px_h_ = px_h;
    has_last_drawn_px_rc_ = false;
    has_cached_clip_ = false;
    has_cached_geo_ = false;
}

D2D1_RECT_F NotchWindow::compute_stable_expanded_rect(float nav_extra_h) const {
    float tw = 680.0f, th = 276.0f, trb = 32.0f, tre = 22.0f;
    compute_active_expanded_dimensions(tw, th, trb, tre);
    th += nav_extra_h;
    float bx = 0.0f, by = 0.0f;
    snap_notch_body_rect_to_pixel_grid(cfg_, canvas_w_dip_, canvas_h_dip_, dpr_, tw, th, trb, tre, bx, by);
    return D2D1::RectF(bx, by, bx + tw, by + th);
}

bool NotchWindow::is_morphing_expand() const {
    if (!anim_timer_active_) return false;
    float e = anim_expand_.position;
    if (expanded_ || drag_over_) {
        // Stay in morph mode through the entire open spring tail (expand_morph_in_flight_) so anim_w_/anim_h_
        // never snap mid-open, while height-only already-open view changes stay 1:1 without bloom/zoom.
        return expand_morph_in_flight_ || (std::abs(1.0f - e) > 0.012f) || (std::abs(anim_expand_.velocity) > 0.08f);
    }
    return (e > 0.004f) || (std::abs(anim_expand_.velocity) > 0.04f);
}

void NotchWindow::draw_active_panel_body(
    ID2D1DeviceContext* dc,
    const D2D1_RECT_F& cr,
    float panel_a
) {
    bool is_light = resolve_is_light();
    if (frame_state_.settings_active) {
        draw_notch_settings_panel(
            dc, shared_->dwrite_factory(), cr,
            cfg_, settings_, settings_inter_, is_light, panel_a
        );
    } else if (frame_state_.notif_active) {
        draw_notch_notif_panel(
            dc, shared_->dwrite_factory(), cr,
            notifs_, notif_inter_, is_light, panel_a
        );
    } else if (frame_state_.current_tab_idx == kNotchAiChatTabId) {
        draw_notch_ai_chat_panel(
            dc, shared_->dwrite_factory(), cr,
            ai_chat_, ai_chat_inter_, is_light, panel_a
        );
    } else if (frame_state_.current_tab_idx == 10) {
        draw_notch_prayer_panel(
            dc, shared_->dwrite_factory(), cr,
            prayer_, prayer_inter_, frame_state_.has_prev, frame_state_.has_next,
            frame_state_.unread_notifs, is_light, panel_a, frame_state_.show_settings_button
        );
    } else if (frame_state_.current_tab_idx == 9) {
        draw_notch_water_panel(
            dc, shared_->dwrite_factory(), cr,
            water_, water_inter_, is_light, panel_a
        );
    } else if (frame_state_.current_tab_idx == 8) {
        draw_notch_clipboard_panel(
            dc, shared_->dwrite_factory(), cr,
            clip_, clip_inter_, is_light, panel_a
        );
    } else if (frame_state_.current_tab_idx == 7) {
        draw_notch_notes_panel(
            dc, shared_->dwrite_factory(), cr,
            notes_, notes_inter_, is_light, panel_a
        );
    } else if (frame_state_.current_tab_idx == 6) {
        draw_notch_volume_mixer_panel(
            dc, shared_->dwrite_factory(), cr,
            mixer_, mixer_inter_, is_light, panel_a
        );
    } else if (frame_state_.current_tab_idx == 5) {
        draw_notch_sysmon_panel(
            dc, shared_->dwrite_factory(), cr,
            sysmon_, sysmon_inter_, is_light, panel_a
        );
    } else if (frame_state_.current_tab_idx == 4) {
        draw_notch_dropshelf_panel(
            dc, shared_->dwrite_factory(), cr,
            shelf_, shelf_inter_, is_light, panel_a
        );
    } else if (frame_state_.current_tab_idx == 3) {
        draw_notch_pomodoro_panel(
            dc, shared_->dwrite_factory(), cr,
            pomo_, todo_, pomo_inter_, is_light, panel_a
        );
    } else if (frame_state_.current_tab_idx == 2) {
        draw_notch_todo_panel(
            dc, shared_->dwrite_factory(), cr,
            todo_, todo_inter_, is_light, panel_a
        );
    } else if (frame_state_.current_tab_idx == 1) {
        draw_notch_control_center_panel(
            dc, shared_->dwrite_factory(), cr,
            control_, control_inter_, is_light, panel_a
        );
    } else {
        draw_notch_media_expanded_panel(
            dc, shared_->dwrite_factory(), cr,
            media_, media_inter_, is_light, panel_a, media_artwork_.cover_bitmap()
        );
    }
}

void NotchWindow::capture_tab_transition_snapshot(float dir) {
    if (!expanded_ || !shared_ || !shared_->is_ready()) return;
    if ((last_body_rect_.right - last_body_rect_.left) < 20.0f ||
        (last_body_rect_.bottom - last_body_rect_.top) < 20.0f) {
        return;
    }
    int px_w = std::max(1, static_cast<int>(std::round(canvas_w_dip_ * dpr_)));
    int px_h = std::max(1, static_cast<int>(std::round(canvas_h_dip_ * dpr_)));
    ensure_render_surfaces(px_w, px_h);
    if (!offscreen_dc_) return;
    if (!tab_prev_bmp_) {
        D2D1_BITMAP_PROPERTIES1 bp{};
        bp.pixelFormat = D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED);
        bp.dpiX = 96.0f * dpr_;
        bp.dpiY = 96.0f * dpr_;
        bp.bitmapOptions = D2D1_BITMAP_OPTIONS_TARGET;
        offscreen_dc_->CreateBitmap(D2D1::SizeU(static_cast<UINT32>(px_w), static_cast<UINT32>(px_h)), nullptr, 0, bp, tab_prev_bmp_.put());
    }
    if (!tab_prev_bmp_) return;

    float s = expanded_content_scale();
    D2D1_RECT_F logical_body = unscaled_expanded_body_rect(last_body_rect_);
    float logical_nav_extra = (s > 0.01f) ? (last_nav_extra_h_ / s) : last_nav_extra_h_;
    D2D1_RECT_F cr = compute_notch_panel_content_rect(
        logical_body, frame_state_.hide_title_bar, frame_state_.hide_page_dots, logical_nav_extra
    );
    tab_prev_cr_ = cr;

    offscreen_dc_->SetTarget(tab_prev_bmp_.get());
    offscreen_dc_->BeginDraw();
    offscreen_dc_->SetUnitMode(D2D1_UNIT_MODE_DIPS);
    offscreen_dc_->SetDpi(96.0f * dpr_, 96.0f * dpr_);
    offscreen_dc_->SetTransform(D2D1::Matrix3x2F::Identity());
    offscreen_dc_->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    offscreen_dc_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    offscreen_dc_->Clear(D2D1::ColorF(0, 0, 0, 0));
    offscreen_dc_->PushAxisAlignedClip(cr, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    draw_active_panel_body(offscreen_dc_.get(), cr, 1.0f);
    offscreen_dc_->PopAxisAlignedClip();
    if (SUCCEEDED(offscreen_dc_->EndDraw())) {
        tab_trans_valid_ = true;
        tab_trans_t_ = 0.0f;
        tab_trans_dir_ = dir;
        anim_tab_slide_.snap(0.0f);
    }
    if (offscreen_bmp_) {
        offscreen_dc_->SetTarget(offscreen_bmp_.get());
    }
}

void NotchWindow::draw_expanded_panel_contents(
    ID2D1DeviceContext* dc,
    const D2D1_RECT_F& body_rect,
    float nav_extra_h,
    float panel_a,
    bool apply_slide
) {
    bool is_light = resolve_is_light();
    float s = expanded_content_scale();
    bool scaled = (s < 0.999f);
    D2D1_MATRIX_3X2_F prev_xf{};
    D2D1_RECT_F logical_body = body_rect;
    float logical_nav_extra = nav_extra_h;
    if (scaled) {
        dc->GetTransform(&prev_xf);
        D2D1_POINT_2F pivot = expanded_scale_pivot(body_rect);
        logical_body = unscaled_expanded_body_rect(body_rect);
        logical_nav_extra = nav_extra_h / s;
        dc->SetTransform(D2D1::Matrix3x2F::Scale(s, s, pivot) * prev_xf);
    }

    draw_notch_panel_nav_header(
        dc, shared_->dwrite_factory(), logical_body,
        idle_, frame_state_, is_light, panel_a
    );
    bool overlay_open =
        (frame_state_.current_tab_idx == 1 && (control_.mode_dropdown_open || control_.power_menu_open)) ||
        (frame_state_.current_tab_idx == 3 && pomo_.task_dropdown_open);
    if (overlay_open) {
        draw_notch_panel_page_dots(
            dc, shared_->dwrite_factory(), logical_body,
            frame_state_, is_light, panel_a * 0.25f
        );
    }
    D2D1_RECT_F cr = compute_notch_panel_content_rect(
        logical_body, frame_state_.hide_title_bar, frame_state_.hide_page_dots, logical_nav_extra
    );

    if (apply_slide && tab_trans_valid_ && tab_trans_t_ < 0.995f && tab_prev_bmp_) {
        float t = std::clamp(tab_trans_t_, 0.0f, 1.0f);
        float inv = 1.0f - t;
        float ease = 1.0f - inv * inv * inv; // Cubic ease-out (210ms)

        // Outgoing panel glides out (-28px * dir) while fading 1 -> 0
        float out_a = std::clamp((1.0f - ease) * panel_a, 0.0f, 1.0f);
        if (out_a > 0.01f) {
            float out_dx = -28.0f * tab_trans_dir_ * ease;
            D2D1_RECT_F clip_out = D2D1::RectF(
                std::max(logical_body.left, tab_prev_cr_.left),
                std::max(logical_body.top, tab_prev_cr_.top),
                std::min(logical_body.right, tab_prev_cr_.right),
                std::min(logical_body.bottom, tab_prev_cr_.bottom)
            );
            if (clip_out.right > clip_out.left + 1.0f && clip_out.bottom > clip_out.top + 1.0f) {
                dc->PushAxisAlignedClip(clip_out, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
                D2D1_RECT_F dst_rc = D2D1::RectF(
                    tab_prev_cr_.left + out_dx, tab_prev_cr_.top,
                    tab_prev_cr_.right + out_dx, tab_prev_cr_.bottom
                );
                dc->DrawBitmap(
                    tab_prev_bmp_.get(), dst_rc, out_a,
                    D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, &tab_prev_cr_
                );
                dc->PopAxisAlignedClip();
            }
        }

        // Incoming panel glides in (+28px * dir -> 0) while fading 0 -> 1
        float in_a = std::clamp(ease * panel_a, 0.0f, 1.0f);
        if (in_a > 0.01f) {
            float in_dx = 28.0f * tab_trans_dir_ * (1.0f - ease);
            D2D1_MATRIX_3X2_F base_xf{};
            dc->GetTransform(&base_xf);
            dc->PushAxisAlignedClip(cr, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
            if (std::abs(in_dx) > 0.05f) {
                dc->SetTransform(D2D1::Matrix3x2F::Translation(in_dx, 0.0f) * base_xf);
            }
            draw_active_panel_body(dc, cr, in_a);
            if (std::abs(in_dx) > 0.05f) {
                dc->SetTransform(base_xf);
            }
            dc->PopAxisAlignedClip();
        }
    } else {
        bool do_slide = apply_slide && (std::abs(anim_tab_slide_.position) > 0.35f);
        D2D1_MATRIX_3X2_F base_xf{};
        if (do_slide) {
            dc->GetTransform(&base_xf);
            dc->PushAxisAlignedClip(cr, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
            dc->SetTransform(D2D1::Matrix3x2F::Translation(anim_tab_slide_.position, 0.0f) * base_xf);
        }
        draw_active_panel_body(dc, cr, panel_a);
        if (do_slide) {
            dc->SetTransform(base_xf);
            dc->PopAxisAlignedClip();
        }
    }
    if (!overlay_open) {
        draw_notch_panel_page_dots(
            dc, shared_->dwrite_factory(), logical_body,
            frame_state_, is_light, panel_a
        );
    }
    if (scaled) {
        dc->SetTransform(prev_xf);
    }
}

void NotchWindow::set_optical_capture_timer(UINT interval_ms) {
    if (!hwnd_) {
        current_optical_timer_ms_ = 0;
        return;
    }
    if (interval_ms == 0) {
        if (current_optical_timer_ms_ != 0) {
            KillTimer(hwnd_, kNotchOpticalCaptureTimerId);
            current_optical_timer_ms_ = 0;
        }
        return;
    }
    if (current_optical_timer_ms_ != interval_ms) {
        SetTimer(hwnd_, kNotchOpticalCaptureTimerId, interval_ms, nullptr);
        current_optical_timer_ms_ = interval_ms;
    }
}

void NotchWindow::tick_optical_backdrop() {
    if (!hwnd_ || !shared_ || !shared_->is_ready() || anim_timer_active_) return;
    if (surface_px_w_ <= 0 || surface_px_h_ <= 0) return;

    const NotchIdleMode idle_mode = resolve_idle_mode();
    const bool force_solid_greeting = (!expanded_ && idle_mode == NotchIdleMode::NotifGreeting);
    const bool want_optical = !demo_mode_
        && !force_solid_greeting
        && cfg_.optical_refraction
        && cfg_.surface_mode != NotchSurfaceMode::Solid
        && cfg_.blur > 1.0f;

    float expand_t = std::clamp(anim_expand_.position, 0.0f, 1.0f);
    float nav_extra_h = frame_state_.hide_page_dots ? 0.0f : (kNotchNavbarExpandHeight * expanded_content_scale() * frame_state_.bottom_nav_morph * expand_t);
    float bw = std::max(6.0f, anim_w_.position);
    float bh = std::max(6.0f, anim_h_.position + nav_extra_h);
    float rb = std::max(0.0f, anim_rb_.position);
    float re = std::max(0.0f, anim_re_.position);
    float bx = 0.0f, by = 0.0f;
    NotchConfig pos_cfg = cfg_;
    pos_cfg.island_top_offset = std::max(0.0f, anim_inset_.position);
    if (pos_cfg.island_top_offset > 0.02f) pos_cfg.shape = NotchShape::Island;
    snap_notch_body_rect_to_pixel_grid(pos_cfg, canvas_w_dip_, canvas_h_dip_, dpr_, bw, bh, rb, re, bx, by);

    UINT next_opt_ms = 0;
    const bool need_redraw = liquid_glass_.poll_desktop(
        *shared_,
        hwnd_,
        win_screen_x_,
        win_screen_y_,
        surface_px_w_,
        surface_px_h_,
        bx, by, bw, bh,
        re,
        dpr_,
        pos_cfg,
        want_optical,
        next_opt_ms
    );
    set_optical_capture_timer(next_opt_ms);
    if (need_redraw) {
        render_frame();
    }
}

void NotchWindow::render_frame() {
    if (shared_ && shared_->device_generation() != seen_device_gen_ && hwnd_) {
        detach_dcomp();
        attach_dcomp();
    }
    if (!shared_ || !shared_->is_ready() || !root_visual_) return;

    int px_w = std::max(1, static_cast<int>(std::round(canvas_w_dip_ * dpr_)));
    int px_h = std::max(1, static_cast<int>(std::round(canvas_h_dip_ * dpr_)));
    ensure_render_surfaces(px_w, px_h);

    wfn::float2 sz{ static_cast<float>(px_w), static_cast<float>(px_h) };
    root_visual_.Size(sz);
    backdrop_visual_.Size(sz);
    content_visual_.Size(sz);

    float expand_t = std::clamp(anim_expand_.position, 0.0f, 1.0f);
    float compact_t = std::clamp(anim_compact_.position, 0.0f, 1.0f);
    float nav_extra_h = frame_state_.hide_page_dots ? 0.0f : (kNotchNavbarExpandHeight * expanded_content_scale() * frame_state_.bottom_nav_morph * expand_t);
    last_nav_extra_h_ = nav_extra_h;
    float bw = std::max(6.0f, anim_w_.position);
    float bh = std::max(6.0f, anim_h_.position + nav_extra_h);
    float rb = std::max(0.0f, anim_rb_.position);
    float re = std::max(0.0f, anim_re_.position);
    float bx = 0.0f, by = 0.0f;
    NotchConfig pos_cfg = cfg_;
    pos_cfg.island_top_offset = std::max(0.0f, anim_inset_.position);
    if (pos_cfg.island_top_offset > 0.02f) pos_cfg.shape = NotchShape::Island;
    // Always snap animated and settled geometry onto the exact physical pixel grid with canvas-parity centering
    // so D2D outline, HLSL Liquid Glass SDF, and centered text/icons stay locked 1:1 with zero .5px shimmer or settle snap.
    snap_notch_body_rect_to_pixel_grid(pos_cfg, canvas_w_dip_, canvas_h_dip_, dpr_, bw, bh, rb, re, bx, by);
    const auto at_rest = [](const SpringValue& s) {
        return std::abs(s.position - s.target) < 0.01f && std::abs(s.velocity) < 0.01f;
    };
    const bool body_geometry_settled = at_rest(anim_w_) && at_rest(anim_h_) && at_rest(anim_rb_)
        && at_rest(anim_re_) && at_rest(anim_inset_) && at_rest(anim_expand_)
        && at_rest(anim_compact_) && at_rest(anim_bottom_nav_) && at_rest(anim_drag_overlay_);
    last_body_rect_ = D2D1::RectF(bx, by, bx + bw, by + bh);

    bool geo_dirty = !has_cached_geo_ || !cached_fill_geo_dip_ || !cached_outline_geo_dip_ ||
        std::abs(bx - cached_geo_bx_) > 0.01f || std::abs(by - cached_geo_by_) > 0.01f ||
        std::abs(bw - cached_geo_bw_) > 0.01f || std::abs(bh - cached_geo_bh_) > 0.01f ||
        std::abs(rb - cached_geo_rb_) > 0.01f || std::abs(re - cached_geo_re_) > 0.01f ||
        pos_cfg.shape != cached_geo_shape_ || cfg_.position != cached_geo_pos_;
    if (geo_dirty) {
        cached_fill_geo_dip_ = build_notch_fill_geometry(
            shared_->d2d_factory(), bx, by, bw, bh, re, rb, rb, pos_cfg.shape, cfg_.position, dpr_
        );
        cached_outline_geo_dip_ = build_notch_outline_geometry(
            shared_->d2d_factory(), bx, by, bw, bh, re, rb, rb, pos_cfg.shape, cfg_.position, dpr_
        );
        cached_geo_bx_ = bx; cached_geo_by_ = by; cached_geo_bw_ = bw; cached_geo_bh_ = bh;
        cached_geo_rb_ = rb; cached_geo_re_ = re;
        cached_geo_shape_ = pos_cfg.shape; cached_geo_pos_ = cfg_.position;
        has_cached_geo_ = true;
    }
    auto fill_geo_dip = cached_fill_geo_dip_;
    auto outline_geo_dip = cached_outline_geo_dip_;
    const float clamped_re = compute_notch_surface_metrics(
        bw, bh, re, rb, rb, pos_cfg.shape, cfg_.position, dpr_
    ).re;

    // Compute tight pixel bounds FIRST so HLSL Liquid Glass Pass 2 scissor-shades ONLY current Notch pixels
    int pad_px = static_cast<int>(std::ceil((re + 8.0f) * dpr_));
    RECT curr_px_rc{};
    curr_px_rc.left = std::clamp(static_cast<int>(std::floor(bx * dpr_)) - pad_px, 0, surface_px_w_);
    curr_px_rc.top = std::clamp(static_cast<int>(std::floor(by * dpr_)) - pad_px, 0, surface_px_h_);
    curr_px_rc.right = std::clamp(static_cast<int>(std::ceil((bx + bw) * dpr_)) + pad_px, 0, surface_px_w_);
    curr_px_rc.bottom = std::clamp(static_cast<int>(std::ceil((by + bh) * dpr_)) + pad_px, 0, surface_px_h_);

    // Zero-copy single-surface HLSL Liquid Glass (rendered directly into offscreen_dc_ on the EXACT same frame!)
    // Eliminates async SwapChain double-outline desync and per-frame WinRT geometric clip stalls.
    NotchIdleMode idle_mode = resolve_idle_mode();
    const bool settled_compact = (!expanded_ && !drag_over_ && body_geometry_settled && idle_mode == NotchIdleMode::Compact);
    const RECT drawn_bounds_px = compute_hit_rect_px(bx, by, bw, bh, clamped_re, settled_compact ? 1.0f : 2.0f);
    ensure_hit_region_covers_px(drawn_bounds_px);
    bool is_light = resolve_is_light();
    bool force_solid_greeting = (!expanded_ && idle_mode == NotchIdleMode::NotifGreeting);
    bool want_optical = !demo_mode_
        && !force_solid_greeting
        && cfg_.optical_refraction
        && cfg_.surface_mode != NotchSurfaceMode::Solid
        && cfg_.blur > 1.0f;
    UINT next_opt_ms = 0;
    ID2D1Bitmap1* optical_bmp = liquid_glass_.render_bitmap(
        *shared_,
        offscreen_dc_.get(),
        hwnd_,
        win_screen_x_,
        win_screen_y_,
        surface_px_w_,
        surface_px_h_,
        curr_px_rc,
        bx, by, bw, bh,
        rb, clamped_re,
        dpr_,
        pos_cfg,
        is_light,
        want_optical,
        anim_timer_active_,
        next_opt_ms
    );
    set_optical_capture_timer(next_opt_ms);
    bool optical_active = (optical_bmp != nullptr);

    if (optical_active) {
        // Single-surface compositing owns the glass inside content_visual_; keep backdrop_visual_ hidden (0 clip churn)
        backdrop_visual_.IsVisible(false);
        has_cached_clip_ = false;
    } else if (!force_solid_greeting && cfg_.surface_mode != NotchSurfaceMode::Solid && cfg_.blur > 2.0f && os_backdrop_allowed_) {
        float sigma = std::clamp(cfg_.blur * 0.24f, 1.5f, 22.0f);
        if (!blur_brush_ || std::abs(sigma - cached_blur_sigma_) > 0.5f) {
            blur_brush_ = shared_->create_gaussian_blur_brush(sigma, 1.25f);
            cached_blur_sigma_ = sigma;
            has_cached_clip_ = false;
        }
        bool clip_dirty = !has_cached_clip_ ||
            std::abs(bx - last_clip_bx_) > 0.05f || std::abs(by - last_clip_by_) > 0.05f ||
            std::abs(bw - last_clip_bw_) > 0.05f || std::abs(bh - last_clip_bh_) > 0.05f ||
            std::abs(rb - last_clip_rb_) > 0.05f || std::abs(re - last_clip_re_) > 0.05f ||
            pos_cfg.shape != last_clip_shape_ || cfg_.position != last_clip_pos_;
        if (clip_dirty) {
            auto fill_geo_px = build_notch_fill_geometry(
                shared_->d2d_factory(),
                bx * dpr_, by * dpr_, bw * dpr_, bh * dpr_,
                re * dpr_, rb * dpr_, rb * dpr_,
                pos_cfg.shape, cfg_.position, 1.0f
            );
            if (blur_brush_ && fill_geo_px) {
                auto comp_path = make_composition_path_from_d2d(fill_geo_px.get());
                auto path_geo = shared_->compositor().CreatePathGeometry(comp_path);
                auto clip = shared_->compositor().CreateGeometricClip(path_geo);
                backdrop_visual_.Clip(clip);
                backdrop_visual_.Brush(blur_brush_);
                last_clip_bx_ = bx; last_clip_by_ = by; last_clip_bw_ = bw; last_clip_bh_ = bh;
                last_clip_rb_ = rb; last_clip_re_ = re;
                last_clip_shape_ = pos_cfg.shape; last_clip_pos_ = cfg_.position;
                has_cached_clip_ = true;
            }
        }
        backdrop_visual_.IsVisible(blur_brush_ != nullptr && has_cached_clip_);
    } else {
        backdrop_visual_.IsVisible(false);
        has_cached_clip_ = false;
    }

    if (optical_active != last_optical_active_) {
        last_optical_active_ = optical_active;
        has_last_drawn_px_rc_ = false;
    }

    RECT dirty_px = curr_px_rc;
    if (has_last_drawn_px_rc_) {
        dirty_px.left = std::min(dirty_px.left, last_drawn_px_rc_.left);
        dirty_px.top = std::min(dirty_px.top, last_drawn_px_rc_.top);
        dirty_px.right = std::max(dirty_px.right, last_drawn_px_rc_.right);
        dirty_px.bottom = std::max(dirty_px.bottom, last_drawn_px_rc_.bottom);
    } else {
        dirty_px = RECT{ 0, 0, surface_px_w_, surface_px_h_ };
    }
    last_drawn_px_rc_ = curr_px_rc;
    has_last_drawn_px_rc_ = true;
    if (dirty_px.right <= dirty_px.left || dirty_px.bottom <= dirty_px.top) return;

    // Draw crisp Direct2D + DirectWrite into deterministic (0,0) offscreen bitmap, then dirty-copy to DComp surface
    auto surface_interop = drawing_surface_.as<ABI::Windows::UI::Composition::ICompositionDrawingSurfaceInterop>();
    if (surface_interop && offscreen_dc_ && offscreen_bmp_) {
        bool need_media_art = media_.has_media && (
            (!expanded_ && (idle_mode == NotchIdleMode::LyricsIdle || idle_mode == NotchIdleMode::MediaIdle)) ||
            ((expanded_ || expand_t > 0.20f) && !frame_state_.notif_active && !frame_state_.settings_active && frame_state_.current_tab_idx == 0)
        );
        if (need_media_art) {
            media_artwork_.ensure_ready(offscreen_dc_.get(), media_, !live_media_enabled_ && !is_secondary_instance_);
        }
        ID2D1Bitmap1* greeting_logo_bmp = nullptr;
        if (!expanded_ && idle_mode == NotchIdleMode::NotifGreeting) {
            uint64_t now_ms = GetTickCount64();
            uint64_t elapsed_ms = (now_ms >= idle_notif_.created_ms) ? (now_ms - idle_notif_.created_ms) : 0;
            greeting_logo_bmp = greeting_video_.frame_bitmap_for_time(offscreen_dc_.get(), is_light, elapsed_ms);
        }
        offscreen_dc_->SetTarget(offscreen_bmp_.get());
        offscreen_dc_->BeginDraw();
        offscreen_dc_->SetUnitMode(D2D1_UNIT_MODE_DIPS);
        offscreen_dc_->SetDpi(96.0f * dpr_, 96.0f * dpr_);
        offscreen_dc_->SetTransform(D2D1::Matrix3x2F::Identity());
        offscreen_dc_->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        offscreen_dc_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        D2D1_RECT_F dirty_dip = D2D1::RectF(
            static_cast<float>(dirty_px.left) / dpr_,
            static_cast<float>(dirty_px.top) / dpr_,
            static_cast<float>(dirty_px.right) / dpr_,
            static_cast<float>(dirty_px.bottom) / dpr_
        );
        offscreen_dc_->PushAxisAlignedClip(dirty_dip, D2D1_ANTIALIAS_MODE_ALIASED);
        offscreen_dc_->Clear(D2D1::ColorF(0, 0, 0, 0));

        if (optical_bmp && !force_solid_greeting) {
            // Composite zero-copy HLSL Liquid Glass directly into this exact D2D frame (0ms sync, zero double!)
            D2D1_RECT_F src_px = D2D1::RectF(
                static_cast<float>(curr_px_rc.left),
                static_cast<float>(curr_px_rc.top),
                static_cast<float>(curr_px_rc.right),
                static_cast<float>(curr_px_rc.bottom)
            );
            D2D1_RECT_F dst_dip = D2D1::RectF(
                static_cast<float>(curr_px_rc.left) / dpr_,
                static_cast<float>(curr_px_rc.top) / dpr_,
                static_cast<float>(curr_px_rc.right) / dpr_,
                static_cast<float>(curr_px_rc.bottom) / dpr_
            );
            offscreen_dc_->DrawBitmap(
                optical_bmp,
                dst_dip,
                1.0f,
                D2D1_INTERPOLATION_MODE_NEAREST_NEIGHBOR,
                src_px
            );
        }

        // 1:1 App.tsx:5997: Greeting forces solid pure black/white pill surface so logo-greating.mp4 / gili-greating-light.mp4 blends invisibly
        NotchConfig surf_cfg = cfg_;
        if (!expanded_ && idle_mode == NotchIdleMode::NotifGreeting) {
            surf_cfg.surface_mode = NotchSurfaceMode::Solid;
            surf_cfg.opacity = 1.0f;
            surf_cfg.blur = 0.0f;
            surf_cfg.custom_color_enabled = true;
            surf_cfg.custom_color = is_light ? "#ffffff" : "#000000";
        }
        draw_notch_surface_backdrop(
            offscreen_dc_.get(), fill_geo_dip.get(), outline_geo_dip.get(),
            last_body_rect_, surf_cfg, is_light, optical_active, expand_t
        );

        bool morphing = is_morphing_expand();
        D2D1_RECT_F stable_exp_rect = morphing ? compute_stable_expanded_rect(nav_extra_h) : last_body_rect_;

        // 1:1 React NotchSurface blurred+saturated album artwork ambient mesh spanning body + concave ears.
        // Anchor to stable_exp_rect while expanding/collapsing so cover art never zooms/warps inside the morphing silhouette.
        if (expanded_ && expand_t > 0.22f && !frame_state_.notif_active && !frame_state_.settings_active &&
            frame_state_.current_tab_idx == 0 && media_.has_media) {
            float amb_t = std::clamp((expand_t - 0.22f) / 0.78f, 0.0f, 1.0f);
            float amb_fade = amb_t * amb_t * (3.0f - 2.0f * amb_t);
            bool is_translucent = (cfg_.surface_mode != NotchSurfaceMode::Solid || cfg_.opacity < 0.96f);
            media_artwork_.draw_ambient_mesh(
                offscreen_dc_.get(), fill_geo_dip.get(), stable_exp_rect,
                is_light, is_translucent, amb_fade
            );
        }

        if (expand_t < 0.45f) {
            float idle_fade = std::clamp(1.0f - (expand_t / 0.45f), 0.0f, 1.0f);
            idle_fade = idle_fade * idle_fade * (3.0f - 2.0f * idle_fade);
            if (idle_fade > 0.02f) {
                bool clip_idle_box = (compact_t > 0.01f) || anim_timer_active_;
                if (clip_idle_box) {
                    offscreen_dc_->PushAxisAlignedClip(last_body_rect_, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
                }
                switch (idle_mode) {
                    case NotchIdleMode::QuickTodo:
                    case NotchIdleMode::QuickNote:
                        draw_notch_quick_capture(
                            offscreen_dc_.get(), shared_->dwrite_factory(), last_body_rect_,
                            quick_capture_, quick_capture_inter_, todo_, notes_, is_light, idle_fade
                        );
                        break;
                    case NotchIdleMode::PrayerToast:
                        draw_notch_prayer_toast(offscreen_dc_.get(), shared_->dwrite_factory(), last_body_rect_, prayer_toast_, prayer_, idle_ov_inter_, is_light, idle_fade);
                        break;
                    case NotchIdleMode::WaterToast:
                        draw_notch_water_toast(offscreen_dc_.get(), shared_->dwrite_factory(), last_body_rect_, water_toast_, water_, idle_ov_inter_, is_light, idle_fade);
                        break;
                    case NotchIdleMode::NotifGreeting:
                        draw_notch_greeting_notif(offscreen_dc_.get(), shared_->dwrite_factory(), last_body_rect_, idle_notif_, greeting_logo_bmp, is_light, idle_fade);
                        break;
                    case NotchIdleMode::NotifHud:
                        draw_notch_uniform_hud_pill(offscreen_dc_.get(), shared_->dwrite_factory(), last_body_rect_, hud_, is_light, idle_fade);
                        break;
                    case NotchIdleMode::NotifBanner:
                        draw_notch_idle_notif_banner(offscreen_dc_.get(), shared_->dwrite_factory(), last_body_rect_, idle_notif_, is_light, idle_fade, &idle_ov_inter_);
                        break;
                    case NotchIdleMode::PomoCompleteAlert:
                        draw_notch_pomo_complete_alert(offscreen_dc_.get(), shared_->dwrite_factory(), last_body_rect_, pomo_alert_, idle_ov_inter_, is_light, idle_fade);
                        break;
                    case NotchIdleMode::Compact: {
                        if (compact_t > 0.30f) {
                            float ca = std::clamp((compact_t - 0.30f) / 0.70f, 0.0f, 1.0f) * idle_fade;
                            float cx = (last_body_rect_.left + last_body_rect_.right) * 0.5f;
                            float cy = (last_body_rect_.top + last_body_rect_.bottom) * 0.5f;
                            bool is_side = is_side_center_notch_position(cfg_.position);
                            float bar_w = is_side ? 2.0f : std::min(24.0f, std::max(8.0f, (last_body_rect_.right - last_body_rect_.left) * 0.46f));
                            float bar_h = is_side ? std::min(24.0f, std::max(8.0f, (last_body_rect_.bottom - last_body_rect_.top) * 0.46f)) : 2.0f;
                            winrt::com_ptr<ID2D1SolidColorBrush> bar_br;
                            D2D1_COLOR_F bar_col = is_light
                                ? D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.70f * ca)
                                : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.74f * ca);
                            if (idle_.ai_thinking) {
                                float pulse = 0.55f + 0.45f * (0.5f + 0.5f * std::sin(idle_.ai_thinking_phase * 1.15f));
                                bar_col = is_light
                                    ? D2D1::ColorF(0.04f, 0.52f, 1.0f, pulse * ca)
                                    : D2D1::ColorF(0.22f, 0.74f, 0.97f, pulse * ca);
                            }
                            if (SUCCEEDED(offscreen_dc_->CreateSolidColorBrush(bar_col, bar_br.put())) && bar_br) {
                                D2D1_RECT_F brc = D2D1::RectF(cx - bar_w * 0.5f, cy - bar_h * 0.5f, cx + bar_w * 0.5f, cy + bar_h * 0.5f);
                                offscreen_dc_->FillRoundedRectangle(D2D1::RoundedRect(brc, 1.0f, 1.0f), bar_br.get());
                            }
                        }
                        break;
                    }
                    case NotchIdleMode::PomoIdle: {
                        std::string task_lbl;
                        for (const auto& t : todo_.items) {
                            if (t.id == pomo_.focused_task_id) { task_lbl = t.text; break; }
                        }
                        draw_notch_pomo_idle_pill(offscreen_dc_.get(), shared_->dwrite_factory(), last_body_rect_, cfg_, pomo_, task_lbl, is_light, idle_fade);
                        break;
                    }
                    case NotchIdleMode::LyricsIdle:
                        draw_notch_lyrics_idle_pill(offscreen_dc_.get(), shared_->dwrite_factory(), last_body_rect_, cfg_, media_, media_inter_, idle_ov_inter_, media_artwork_.cover_bitmap(), is_light, idle_fade, idle_.ai_thinking, idle_.ai_thinking_phase);
                        break;
                    case NotchIdleMode::MediaIdle:
                        draw_notch_media_idle_pill(offscreen_dc_.get(), shared_->dwrite_factory(), last_body_rect_, cfg_, media_, media_inter_, media_artwork_.cover_bitmap(), is_light, idle_fade, idle_.ai_thinking, idle_.ai_thinking_phase);
                        break;
                    case NotchIdleMode::StandardIdle:
                    default:
                        if (compact_t < 0.45f) {
                            float std_a = idle_fade * std::clamp(1.0f - (compact_t / 0.45f), 0.0f, 1.0f);
                            if (std_a > 0.02f) {
                                draw_notch_idle_content(offscreen_dc_.get(), shared_->dwrite_factory(), last_body_rect_, cfg_, idle_, is_light, std_a);
                            }
                        }
                        break;
                }
                if (clip_idle_box) {
                    offscreen_dc_->PopAxisAlignedClip();
                }
            }
        }

        if (expand_t > 0.08f && !drag_opened_from_idle_) {
            float fade_t = std::clamp((expand_t - 0.08f) / 0.58f, 0.0f, 1.0f);
            float panel_a = fade_t * fade_t * (3.0f - 2.0f * fade_t);
            if (morphing && fill_geo_dip) {
                // Coupled spring scale + axis travel so panel contents physically bloom & bounce with the frame
                float atx = (stable_exp_rect.left + stable_exp_rect.right) * 0.5f;
                float acx = (last_body_rect_.left + last_body_rect_.right) * 0.5f;
                if (is_left_notch_position(cfg_.position)) {
                    atx = stable_exp_rect.left;
                    acx = last_body_rect_.left;
                } else if (is_right_notch_position(cfg_.position)) {
                    atx = stable_exp_rect.right;
                    acx = last_body_rect_.right;
                }

                float aty = (stable_exp_rect.top + stable_exp_rect.bottom) * 0.5f;
                float acy = (last_body_rect_.top + last_body_rect_.bottom) * 0.5f;
                if (is_top_notch_position(cfg_.position)) {
                    aty = stable_exp_rect.top;
                    acy = last_body_rect_.top;
                } else if (is_bottom_notch_position(cfg_.position)) {
                    aty = stable_exp_rect.bottom;
                    acy = last_body_rect_.bottom;
                }

                float stable_w = std::max(1.0f, stable_exp_rect.right - stable_exp_rect.left);
                float stable_h = std::max(1.0f, stable_exp_rect.bottom - stable_exp_rect.top);
                float curr_w = std::max(1.0f, last_body_rect_.right - last_body_rect_.left);
                float curr_h = std::max(1.0f, last_body_rect_.bottom - last_body_rect_.top);
                float ratio = 0.55f * (curr_h / stable_h) + 0.45f * (curr_w / stable_w);
                // Cap content scale at 1.0 so overshoot never magnifies/wobbles DirectWrite glyphs
                float content_scale = std::clamp(0.94f + 0.06f * std::min(1.0f, ratio), 0.94f, 1.0f);

                // Damp axis travel smoothly to 0 as expand_t approaches 1.0 so morph exit has zero pop
                float travel_damp = std::clamp(1.0f - expand_t, 0.0f, 1.0f);
                float travel_dx = 0.0f;
                float travel_dy = 0.0f;
                if (is_top_notch_position(cfg_.position)) {
                    travel_dy = std::clamp((curr_h - stable_h) * 0.14f, -10.0f, 0.0f) * travel_damp;
                } else if (is_bottom_notch_position(cfg_.position)) {
                    travel_dy = -std::clamp((curr_h - stable_h) * 0.14f, -10.0f, 0.0f) * travel_damp;
                } else if (is_left_notch_position(cfg_.position)) {
                    travel_dx = std::clamp((curr_w - stable_w) * 0.14f, -10.0f, 0.0f) * travel_damp;
                } else if (is_right_notch_position(cfg_.position)) {
                    travel_dx = -std::clamp((curr_w - stable_w) * 0.14f, -10.0f, 0.0f) * travel_damp;
                }

                D2D1_LAYER_PARAMETERS1 lp = D2D1::LayerParameters1(
                    D2D1::InfiniteRect(),
                    fill_geo_dip.get(),
                    D2D1_ANTIALIAS_MODE_PER_PRIMITIVE,
                    D2D1::IdentityMatrix(),
                    panel_a,
                    nullptr,
                    D2D1_LAYER_OPTIONS1_NONE
                );
                offscreen_dc_->PushLayer(lp, nullptr);
                float dx = (acx - atx) + travel_dx;
                float dy = (acy - aty) + travel_dy;
                bool has_xf = (std::abs(dx) > 0.05f || std::abs(dy) > 0.05f || std::abs(content_scale - 1.0f) > 0.0005f);
                if (has_xf) {
                    D2D1::Matrix3x2F xf =
                        D2D1::Matrix3x2F::Translation(dx, dy) *
                        D2D1::Matrix3x2F::Scale(content_scale, content_scale, D2D1::Point2F(acx, acy));
                    offscreen_dc_->SetTransform(xf);
                }
                draw_expanded_panel_contents(offscreen_dc_.get(), stable_exp_rect, nav_extra_h, 1.0f, true);
                if (has_xf) {
                    offscreen_dc_->SetTransform(D2D1::Matrix3x2F::Identity());
                }
                offscreen_dc_->PopLayer();
            } else if (!body_geometry_settled && fill_geo_dip) {
                // Already-open view height morph (Notif Center, Control Center submenu, AI Chat tall, bottom nav):
                // clip cleanly to the morphing silhouette at 1:1 scale so contents stay rock-steady.
                D2D1_LAYER_PARAMETERS1 lp = D2D1::LayerParameters1(
                    D2D1::InfiniteRect(),
                    fill_geo_dip.get(),
                    D2D1_ANTIALIAS_MODE_PER_PRIMITIVE,
                    D2D1::IdentityMatrix(),
                    1.0f,
                    nullptr,
                    D2D1_LAYER_OPTIONS1_NONE
                );
                offscreen_dc_->PushLayer(lp, nullptr);
                draw_expanded_panel_contents(offscreen_dc_.get(), last_body_rect_, nav_extra_h, panel_a, true);
                offscreen_dc_->PopLayer();
            } else {
                draw_expanded_panel_contents(offscreen_dc_.get(), last_body_rect_, nav_extra_h, panel_a, true);
            }
        }

        float drag_ov_a = std::clamp(anim_drag_overlay_.position, 0.0f, 1.0f);
        if (drag_over_ && drag_ov_a < 0.05f) {
            drag_ov_a = std::clamp(expand_t, 0.0f, 1.0f);
        }
        if (drag_ov_a > 0.02f) {
            draw_notch_drag_over_overlay(
                offscreen_dc_.get(),
                shared_->dwrite_factory(),
                fill_geo_dip.get(),
                last_body_rect_,
                is_light,
                drag_ov_a,
                drag_overlay_bounce_sec_
            );
        }

        offscreen_dc_->PopAxisAlignedClip();
        HRESULT end_hr = offscreen_dc_->EndDraw();
        if (FAILED(end_hr)) {
            if (shared_ && shared_->check_and_recover_device_lost(end_hr) && hwnd_) {
                detach_dcomp();
                attach_dcomp();
            }
            return;
        }
        {
            winrt::com_ptr<ID2D1DeviceContext> dc;
            POINT offset{};
            HRESULT b_hr = surface_interop->BeginDraw(&dirty_px, IID_PPV_ARGS(dc.put()), &offset);
            if (SUCCEEDED(b_hr) && dc) {
                dc->SetUnitMode(D2D1_UNIT_MODE_PIXELS);
                dc->SetTransform(D2D1::Matrix3x2F::Identity());
                dc->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_COPY);
                D2D1_RECT_F src = D2D1::RectF(
                    static_cast<float>(dirty_px.left),
                    static_cast<float>(dirty_px.top),
                    static_cast<float>(dirty_px.right),
                    static_cast<float>(dirty_px.bottom)
                );
                D2D1_RECT_F dst = D2D1::RectF(
                    static_cast<float>(offset.x),
                    static_cast<float>(offset.y),
                    static_cast<float>(offset.x + (dirty_px.right - dirty_px.left)),
                    static_cast<float>(offset.y + (dirty_px.bottom - dirty_px.top))
                );
                dc->DrawBitmap(offscreen_bmp_.get(), &dst, 1.0f, D2D1_INTERPOLATION_MODE_NEAREST_NEIGHBOR, &src);
                dc->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_SOURCE_OVER);
                dc->SetUnitMode(D2D1_UNIT_MODE_DIPS);
                HRESULT p_hr = surface_interop->EndDraw();
                if (FAILED(p_hr) && shared_ && shared_->check_and_recover_device_lost(p_hr) && hwnd_) {
                    detach_dcomp();
                    attach_dcomp();
                    return;
                }
                QueryPerformanceCounter(&last_render_qpc_);
                has_last_render_qpc_ = true;
            } else if (FAILED(b_hr) && shared_ && shared_->check_and_recover_device_lost(b_hr) && hwnd_) {
                detach_dcomp();
                attach_dcomp();
                return;
            }
        }
    }
}

D2D1_RECT_F NotchWindow::media_content_rect() const {
    float s = expanded_content_scale();
    D2D1_RECT_F logical_body = unscaled_expanded_body_rect(last_body_rect_);
    float logical_nav_extra = (s > 0.01f) ? (last_nav_extra_h_ / s) : last_nav_extra_h_;
    return compute_notch_panel_content_rect(
        logical_body,
        frame_state_.hide_title_bar,
        frame_state_.hide_page_dots,
        logical_nav_extra
    );
}

D2D1_RECT_F NotchWindow::ai_chat_expanded_content_rect() const {
    D2D1_RECT_F logical_body = unscaled_expanded_body_rect(compute_stable_expanded_rect(0.0f));
    return compute_notch_panel_content_rect(
        logical_body,
        false,
        !cfg_.show_page_dots,
        0.0f
    );
}

bool NotchWindow::save_snapshot_png(const std::wstring& path) {
    if (!offscreen_dc_ || !offscreen_bmp_ || surface_px_w_ <= 0 || surface_px_h_ <= 0) return false;
    D2D1_BITMAP_PROPERTIES1 bp{};
    bp.pixelFormat = D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED);
    bp.bitmapOptions = D2D1_BITMAP_OPTIONS_CPU_READ | D2D1_BITMAP_OPTIONS_CANNOT_DRAW;
    winrt::com_ptr<ID2D1Bitmap1> cpu_bmp;
    if (FAILED(offscreen_dc_->CreateBitmap(
            D2D1::SizeU(static_cast<UINT32>(surface_px_w_), static_cast<UINT32>(surface_px_h_)),
            nullptr, 0, bp, cpu_bmp.put()))) {
        return false;
    }
    if (FAILED(cpu_bmp->CopyFromBitmap(nullptr, offscreen_bmp_.get(), nullptr))) return false;
    D2D1_MAPPED_RECT mapped{};
    if (FAILED(cpu_bmp->Map(D2D1_MAP_OPTIONS_READ, &mapped))) return false;

    bool ok = false;
    winrt::com_ptr<IWICImagingFactory> wic;
    if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(wic.put())))) {
        winrt::com_ptr<IWICStream> stream;
        winrt::com_ptr<IWICBitmapEncoder> enc;
        winrt::com_ptr<IWICBitmapFrameEncode> frame;
        if (SUCCEEDED(wic->CreateStream(stream.put())) &&
            SUCCEEDED(stream->InitializeFromFilename(path.c_str(), GENERIC_WRITE)) &&
            SUCCEEDED(wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, enc.put())) &&
            SUCCEEDED(enc->Initialize(stream.get(), WICBitmapEncoderNoCache)) &&
            SUCCEEDED(enc->CreateNewFrame(frame.put(), nullptr)) &&
            SUCCEEDED(frame->Initialize(nullptr)) &&
            SUCCEEDED(frame->SetSize(static_cast<UINT>(surface_px_w_), static_cast<UINT>(surface_px_h_)))) {
            WICPixelFormatGUID pf = GUID_WICPixelFormat32bppPBGRA;
            if (SUCCEEDED(frame->SetPixelFormat(&pf)) &&
                SUCCEEDED(frame->WritePixels(static_cast<UINT>(surface_px_h_), mapped.pitch, mapped.pitch * static_cast<UINT>(surface_px_h_), mapped.bits)) &&
                SUCCEEDED(frame->Commit()) &&
                SUCCEEDED(enc->Commit())) {
                ok = true;
            }
        }
    }
    cpu_bmp->Unmap();
    return ok;
}

void NotchWindow::tick_media_playback() {
    LARGE_INTEGER now_qpc{};
    QueryPerformanceCounter(&now_qpc);
    float dt = 0.016f;
    if (has_last_media_qpc_ && qpc_freq_.QuadPart > 0) {
        dt = static_cast<float>(static_cast<double>(now_qpc.QuadPart - last_media_qpc_.QuadPart) /
                                static_cast<double>(qpc_freq_.QuadPart));
    }
    last_media_qpc_ = now_qpc;
    has_last_media_qpc_ = true;
    dt = std::clamp(dt, 0.001f, 0.05f);

    NotchIdleMode idle_mode = resolve_idle_mode();
    bool on_media_tab = (expanded_ && !frame_state_.notif_active && !frame_state_.settings_active && frame_state_.current_tab_idx == 0);
    bool on_idle_media = (!expanded_ && (idle_mode == NotchIdleMode::LyricsIdle || idle_mode == NotchIdleMode::MediaIdle));
    bool on_water_tab = (expanded_ && !frame_state_.notif_active && !frame_state_.settings_active && frame_state_.current_tab_idx == 9);
    bool needs_redraw = false;
    if (media_.has_media && media_.is_playing && !media_inter_.is_seeking) {
        media_.position_sec += static_cast<double>(dt);
        if (media_.duration_sec > 0.5 && media_.position_sec >= media_.duration_sec) {
            media_.position_sec = media_.duration_sec;
        }
        if (on_media_tab || on_idle_media) {
            media_inter_.viz_phase += dt * 7.5f;
            for (size_t i = 0; i < media_.spectrum.size(); ++i) {
                float v = 0.45f
                    + 0.34f * std::sin(media_inter_.viz_phase + static_cast<float>(i) * 0.65f)
                    + 0.18f * std::cos(media_inter_.viz_phase * 1.7f - static_cast<float>(i) * 0.4f);
                media_.spectrum[i] = std::clamp(v, 0.16f, 0.98f);
            }
            needs_redraw = true;
        }
        // Continuous vertical lyrics scroll in Idle (matching music tab critically damped spring scroll)
        if (!expanded_ && idle_mode == NotchIdleMode::LyricsIdle) {
            if (media_.lyrics_loading) {
                idle_ov_inter_.lyric_loading_phase += dt;
                needs_redraw = true;
            } else if (media_.lyrics_synced) {
                int cur_idx = find_active_lyric_line_index(media_.lyrics, media_.position_sec + media_.lyrics_offset_sec + 0.2);
                if (cur_idx != idle_ov_inter_.last_lyric_line_idx) {
                    idle_ov_inter_.prev_lyric_line_idx = idle_ov_inter_.last_lyric_line_idx;
                    idle_ov_inter_.last_lyric_line_idx = cur_idx;
                    idle_ov_inter_.lyric_fade_t = (idle_ov_inter_.prev_lyric_line_idx >= 0) ? 0.0f : 1.0f;
                    idle_ov_inter_.lyric_marquee_sec = 0.0f;
                    float target_px = static_cast<float>(std::max(0, cur_idx)) * kIdleLyricRowPitch;
                    if (!idle_ov_inter_.idle_lyric_scroll_init || cur_idx < 0 ||
                        std::abs(target_px - idle_ov_inter_.idle_lyric_scroll.position) > 2.5f * kIdleLyricRowPitch) {
                        idle_ov_inter_.idle_lyric_scroll.snap(target_px);
                        idle_ov_inter_.idle_lyric_scroll_init = true;
                    } else {
                        idle_ov_inter_.idle_lyric_scroll.target = target_px;
                    }
                    float prev_w = anim_w_.position;
                    update_spring_targets(false);
                    // Only expand HRGN before animation when growing wider; when shrinking, tighten HRGN after spring settles (zero edge clip!)
                    if (anim_w_.target > prev_w + 1.0f) {
                        set_hit_region_for_state(false);
                    }
                    start_anim_timer();
                }
                if (!anim_timer_active_) {
                    if (idle_ov_inter_.lyric_fade_t < 1.0f) {
                        idle_ov_inter_.lyric_fade_t = std::min(1.0f, idle_ov_inter_.lyric_fade_t + dt / 0.24f);
                        needs_redraw = true;
                    }
                    if (idle_ov_inter_.idle_lyric_scroll_init &&
                        idle_ov_inter_.idle_lyric_scroll.step(dt, SpringParams{ 180.0f, 27.0f, 1.0f })) {
                        needs_redraw = true;
                    }
                }
                idle_ov_inter_.lyric_marquee_sec += dt;
            }
        }
    }

    const float lyrics_w = (cfg_.tab_size_preset == NotchSizePreset::Large) ? 356.0f : 296.0f;
    if (on_media_tab && step_notch_lyrics_scroll(media_, media_inter_, dt, shared_ ? shared_->dwrite_factory() : nullptr, lyrics_w)) {
        needs_redraw = true;
    }

    if (!expanded_ && idle_mode == NotchIdleMode::NotifGreeting) {
        uint64_t now = GetTickCount64();
        if (!idle_notif_.greeting_expanded && idle_notif_.greeting_stage2_ms > 0 && now >= idle_notif_.greeting_stage2_ms) {
            idle_notif_.greeting_expanded = true;
            idle_notif_.greeting_expand_t = 0.0f;
            set_hit_region_for_state(false);
            update_spring_targets(false);
            start_anim_timer();
        }
        if (idle_notif_.greeting_expanded && idle_notif_.greeting_expand_t < 1.0f) {
            // 1:1 GreetingNotification.tsx: delay 80ms + 350ms ease-out text reveal
            if (idle_notif_.greeting_stage2_ms == 0 || now >= idle_notif_.greeting_stage2_ms + 80) {
                idle_notif_.greeting_expand_t = std::min(1.0f, idle_notif_.greeting_expand_t + dt / 0.35f);
            }
        }
        needs_redraw = true;
    }

    if (!expanded_ && idle_.ai_thinking &&
        (idle_mode == NotchIdleMode::StandardIdle || idle_mode == NotchIdleMode::Compact ||
         idle_mode == NotchIdleMode::MediaIdle || idle_mode == NotchIdleMode::LyricsIdle)) {
        idle_.ai_thinking_phase = std::fmod(idle_.ai_thinking_phase + dt * 5.2f, 6.2831853f);
        needs_redraw = true;
    }

    if (on_water_tab) {
        if (water_step_animation(water_, dt)) {
            needs_redraw = true;
        }
    }

    if (needs_redraw) {
        request_render();
    }
}

void NotchWindow::handle_demo_button(int idx) {
    if (idx == 0) {
        cfg_.idle_style = next_notch_idle_style(cfg_.idle_style);
        apply_config(cfg_);
    } else if (idx == 1) {
        cfg_.position = next_notch_position(cfg_.position);
        update_window_placement();
        apply_config(cfg_);
    } else if (idx == 2) {
        cfg_.shape = (cfg_.shape == NotchShape::Notch) ? NotchShape::Island : NotchShape::Notch;
        apply_config(cfg_);
    } else if (idx == 3) {
        set_expanded(false);
        trigger_hud(NotchHudKind::Volume, 72, false, "Volume", 2600);
    }
}

LRESULT CALLBACK NotchWindow::wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    NotchWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = static_cast<NotchWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->hwnd_ = hwnd;
    } else {
        self = reinterpret_cast<NotchWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (self) {
        return crash_guard_wndproc("NotchWindow", hwnd, msg, wp, lp, [&]() {
            return self->handle_message(msg, wp, lp);
        });
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT NotchWindow::handle_message(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case kMsgNotchVsyncTick:
            if (vsync_shared_) {
                vsync_shared_->posted.store(false, std::memory_order_release);
            }
            if (anim_timer_active_) {
                tick_animation();
            }
            return 0;

        case WM_MOUSEACTIVATE:
            if (!demo_mode_ && !has_focused_text_input()) {
                return MA_NOACTIVATE;
            }
            return MA_ACTIVATE;

        case WM_CAPTURECHANGED:
        case WM_CANCELMODE:
            reset_pointer_drag_state();
            return 0;

        case kMsgNotchSmtcUpdate:
            handle_smtc_update();
            if (media_update_cb_) media_update_cb_(media_);
            return 0;

        case kMsgNotchLyricsUpdate:
            handle_lyrics_update();
            if (media_update_cb_) media_update_cb_(media_);
            return 0;

        case WM_TIMER:
            if (wp == kNotchAnimTimerId) {
                tick_animation();
                return 0;
            }
            if (wp == kNotchOpticalCaptureTimerId) {
                tick_optical_backdrop();
                return 0;
            }
            if (wp == kNotchCaptureDetectTimerId) {
                const bool want = !demo_mode_
                    && cfg_.optical_refraction
                    && cfg_.surface_mode != NotchSurfaceMode::Solid
                    && cfg_.blur > 1.0f;
                liquid_glass_.handle_capture_detect_tick(hwnd_, want);
                if (++backdrop_luma_tick_ >= 3) {
                    backdrop_luma_tick_ = 0;
                    refresh_backdrop_luma();
                }
                return 0;
            }
            if (wp == kNotchClockTimerId) {
                bool dirty = refresh_clock_if_needed();
                uint64_t now_tick = GetTickCount64();
                if (ai_chat_.copied_until_ms > 0 && now_tick >= ai_chat_.copied_until_ms) {
                    ai_chat_.copied_until_ms = 0;
                    ai_chat_.copied_msg_id.clear();
                    if (expanded_ && frame_state_.current_tab_idx == kNotchAiChatTabId) dirty = true;
                }
                if (ai_chat_.copied_code_until_ms > 0 && now_tick >= ai_chat_.copied_code_until_ms) {
                    ai_chat_.copied_code_until_ms = 0;
                    ai_chat_.copied_code_key.clear();
                    if (expanded_ && frame_state_.current_tab_idx == kNotchAiChatTabId) dirty = true;
                }
                if (pomo_.is_running) {
                    NotchPomoMode prev_mode = pomo_.mode;
                    bool completed = pomo_tick_one_second(pomo_);
                    idle_.pomodoro_active = pomo_.is_running && pomo_.settings.show_idle_timer;
                    idle_.pomodoro_text = pomo_format_mmss(pomo_.remaining_sec);
                    if (completed) {
                        if (!is_secondary_instance_) {
                            if (pomo_.settings.sound_on_complete) {
                                emit_action("play_sound", "pomodoro");
                            }
                            if (pomo_.settings.mute_notifs_on_focus) {
                                bool dnd_next = (pomo_.is_running && pomo_.mode == NotchPomoMode::Focus);
                                notifs_.dnd_active = dnd_next;
                                control_.focus_mode = dnd_next ? NotchFocusMode::Dnd : NotchFocusMode::Normal;
                                emit_action("toggle_dnd", "", "", 0.0, dnd_next);
                            }
                            sync_store_section_to_host("pomodoro");
                        } else if (pomo_.settings.mute_notifs_on_focus) {
                            bool dnd_next = (pomo_.is_running && pomo_.mode == NotchPomoMode::Focus);
                            notifs_.dnd_active = dnd_next;
                            control_.focus_mode = dnd_next ? NotchFocusMode::Dnd : NotchFocusMode::Normal;
                        }
                        std::string task_lbl;
                        for (const auto& t : todo_.items) {
                            if (t.id == pomo_.focused_task_id) { task_lbl = t.text; break; }
                        }
                        bool was_focus = (prev_mode == NotchPomoMode::Focus);
                        int next_mins = (pomo_.mode == NotchPomoMode::Focus) ? pomo_.settings.focus_min
                            : (pomo_.mode == NotchPomoMode::LongBreak ? pomo_.settings.long_break_min : pomo_.settings.short_break_min);
                        pomo_alert_ = NotchPomoAlertState{
                            true, was_focus, next_mins,
                            pomo_.current_cycle_session, pomo_.settings.sessions_per_cycle,
                            pomo_.focus_minutes_today, task_lbl
                        };
                        if (!expanded_) {
                            set_hit_region_for_state(false);
                            update_spring_targets(false);
                            start_anim_timer();
                        }
                    }
                    dirty = true;
                }
                if (todo_.armed_delete_id >= 0 && todo_.armed_delete_until_ms > 0 && GetTickCount64() >= todo_.armed_delete_until_ms) {
                    todo_.armed_delete_id = -1;
                    todo_.armed_delete_until_ms = 0;
                    dirty = true;
                }
                if (shelf_.transfer_mode != NotchShelfTransferMode::Idle && shelf_.transfer_remaining_sec > 0) {
                    --shelf_.transfer_remaining_sec;
                    dirty = true;
                }
                if (shelf_.copied_file_id >= 0 && GetTickCount64() >= shelf_.copied_until_ms) {
                    shelf_.copied_file_id = -1;
                    dirty = true;
                }
                if (notifs_.armed_clear_all && GetTickCount64() >= notifs_.armed_clear_until_ms) {
                    notifs_.armed_clear_all = false;
                    dirty = true;
                }
                if (is_quick_capture_active() && !quick_capture_.saved) {
                    quick_capture_.caret_visible = !quick_capture_.caret_visible;
                    dirty = true;
                }
                if (notes_.armed_delete_id >= 0 && GetTickCount64() >= notes_.armed_delete_until_ms) {
                    notes_.armed_delete_id = -1;
                    dirty = true;
                }
                if (notes_.copied && GetTickCount64() >= notes_.copied_until_ms) {
                    notes_.copied = false;
                    dirty = true;
                }
                if (clip_.copied_id >= 0 && GetTickCount64() >= clip_.copied_until_ms) {
                    clip_.copied_id = -1;
                    dirty = true;
                }
                if (clip_.copied_ocr_id >= 0 && GetTickCount64() >= clip_.copied_ocr_until_ms) {
                    clip_.copied_ocr_id = -1;
                    dirty = true;
                }
                auto slot_needs_sysmon = [](NotchIdleSlotKind k) {
                    return k == NotchIdleSlotKind::Cpu || k == NotchIdleSlotKind::Ram
                        || k == NotchIdleSlotKind::NetSpeed || k == NotchIdleSlotKind::Ping;
                };
                bool need_sysmon = (expanded_ && frame_state_.current_tab_idx == 5 && !frame_state_.notif_active) ||
                    (!expanded_ && (slot_needs_sysmon(cfg_.left_slot) || slot_needs_sysmon(cfg_.center_slot)
                                    || slot_needs_sysmon(cfg_.right_slot)));
                if (need_sysmon) {
                    sysmon_sample_live_tick(sysmon_);
                    dirty = true;
                }
                idle_.cpu_pct = sysmon_.cpu_usage;
                idle_.ram_pct = sysmon_.mem_usage;
                idle_.net_mbps = sysmon_.wifi_down_mbps;
                idle_.ping_ms = sysmon_.ping_ms;
                idle_.weather_temp = frame_state_.weather_temp;
                idle_.unread_notif_count = notif_unread_count(notifs_);
                idle_.shelf_count = static_cast<int>(shelf_.files.size());
                int pending_todos = 0;
                for (const auto& t : todo_.items) if (!t.completed) ++pending_todos;
                idle_.todo_pending_count = pending_todos;
                idle_.focus_mode = static_cast<int>(control_.focus_mode);
                {
                    static const char* kPrayerNamesId[5] = { "Subuh", "Dzuhur", "Ashar", "Maghrib", "Isya" };
                    static const char* kPrayerNamesEn[5] = { "Fajr", "Dhuhr", "Asr", "Maghrib", "Isha" };
                    auto pst = prayer_compute_live_status(prayer_);
                    idle_.prayer_next_label = (is_id_ui() ? kPrayerNamesId : kPrayerNamesEn)[std::clamp(pst.next_idx, 0, 4)];
                }
                if (!expanded_ && shared_ && shared_->is_ready() && resolve_idle_mode() == NotchIdleMode::StandardIdle) {
                    // Live values can change slot text width (Off -> 120ms, 0 -> 12 items); grow immediately, resist tiny shrinks
                    float mw = 0.0f, mh = 0.0f, mrb = 0.0f, mre = 0.0f;
                    compute_notch_idle_dimensions_measured(shared_->dwrite_factory(), cfg_, idle_, mw, mh, mrb, mre);
                    if (mw > last_idle_measured_w_ + 1.0f || (last_idle_measured_w_ - mw) > 4.0f) {
                        last_idle_measured_w_ = mw;
                        update_spring_targets(false);
                        set_hit_region_for_state(false);
                        start_anim_timer();
                        dirty = true;
                    }
                }
                if (dirty) {
                    request_render();
                }
                return 0;
            }
            if (wp == kNotchMediaTimerId) {
                tick_media_playback();
                return 0;
            }
            if (wp == kNotchForegroundTimerId) {
                poll_auto_compact_state();
                check_idle_toast_expiry();
                ensure_topmost_if_needed();
                if (!expanded_ && idle_notif_.kind != NotchIdleNotifKind::None) {
                    request_render(); // Keep subtle bottom auto-dismiss progress hairline smooth
                }
                return 0;
            }
            if (wp == kNotchHudExpiryTimerId) {
                KillTimer(hwnd_, kNotchHudExpiryTimerId);
                if (hud_.kind != NotchHudKind::None && GetTickCount64() >= hud_.active_until_ms) {
                    hud_.kind = NotchHudKind::None;
                    update_spring_targets(false);
                    if (!expanded_) {
                        set_hit_region_for_state(false);
                    }
                    render_pending_ = true;
                    start_anim_timer();
                }
                return 0;
            }
            if (wp == kNotchRevealFallbackTimerId) {
                KillTimer(hwnd_, kNotchRevealFallbackTimerId);
                if (pending_initial_reveal_ && hwnd_) {
                    pending_initial_reveal_ = false;
                    update_spring_targets(true);
                    render_frame();
                    ShowWindow(hwnd_, SW_SHOWNOACTIVATE);
                }
                return 0;
            }
            if (wp == kNotchReplayTimerId) {
                tick_queue_replay();
                return 0;
            }
            if (wp == kNotchClickOutsideTimerId) {
                bool qc_open = (!expanded_ && is_quick_capture_active());
                if (!expanded_ && !qc_open) {
                    KillTimer(hwnd_, kNotchClickOutsideTimerId);
                    click_outside_timer_active_ = false;
                    return 0;
                }
                if (drag_over_ || is_shelf_dragging_out_ || file_dialog_open_) {
                    return 0;
                }
                bool any_down = ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0)
                    || ((GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0);
                uint64_t now = GetTickCount64();
                uint64_t opened_at = qc_open ? quick_capture_.opened_at_ms : expanded_opened_at_ms_;
                if (any_down && !outside_mouse_was_down_ &&
                    (now - opened_at >= 180) &&
                    GetCapture() != hwnd_ &&
                    IsWindowEnabled(hwnd_)) {
                    POINT pt{};
                    if (GetCursorPos(&pt) && ScreenToClient(hwnd_, &pt)) {
                        float cx = static_cast<float>(pt.x) / dpr_;
                        float cy = static_cast<float>(pt.y) / dpr_;
                        bool inside = (cx >= last_body_rect_.left - 8.0f && cx <= last_body_rect_.right + 8.0f &&
                                       cy >= last_body_rect_.top - 8.0f && cy <= last_body_rect_.bottom + 8.0f);
                        if (!inside) {
                            if (qc_open) {
                                close_quick_capture();
                                outside_mouse_was_down_ = any_down;
                                return 0;
                            }
                            todo_.composer_open = false;
                            todo_.editing_task_id = -1;
                            notes_.focused_field = NotchNoteEditField::None;
                            clip_.search_focused = false;
                            prayer_.search_focused = false;
                            settings_.weather_search_focused = false;
                            settings_.surface_picker.hex_focused = false;
                            settings_.text_picker.hex_focused = false;
                            close_grace_until_ms_ = now + 350;
                            set_expanded(false);
                            outside_mouse_was_down_ = any_down;
                            return 0;
                        }
                    }
                }
                outside_mouse_was_down_ = any_down;
                return 0;
            }
            if (wp == kNotchCompactHoverTimerId) {
                if (compact_hover_timer_active_) {
                    KillTimer(hwnd_, kNotchCompactHoverTimerId);
                    compact_hover_timer_active_ = false;
                }
                uint64_t now_tick = GetTickCount64();
                if (!expanded_ && control_.focus_mode != NotchFocusMode::Gaming
                    && now_tick >= close_grace_until_ms_ && now_tick >= collapsed_at_ms_ + 220) {
                    POINT cpt{};
                    if (GetCursorPos(&cpt) && ScreenToClient(hwnd_, &cpt)) {
                        float cx = static_cast<float>(cpt.x) / dpr_;
                        float cy = static_cast<float>(cpt.y) / dpr_;
                        if (is_cursor_at_compact_edge(cx, cy)) {
                            apply_default_open_tab();
                            set_expanded(true);
                        }
                    }
                }
                return 0;
            }
            if (wp == kNotchCollapseTimerId) {
                cancel_auto_collapse();
                if (!expanded_ || is_auto_close_blocked()) return 0;
                // Double-check live OS cursor position (1:1 App.tsx:2176 :hover guard)
                POINT cpt{};
                if (GetCursorPos(&cpt) && ScreenToClient(hwnd_, &cpt)) {
                    float cx = static_cast<float>(cpt.x) / dpr_;
                    float cy = static_cast<float>(cpt.y) / dpr_;
                    float pad_l = (cfg_.shape == NotchShape::Island && cfg_.position == NotchPosition::Left) ? (cfg_.island_top_offset + 6.0f) : 6.0f;
                    float pad_r = (cfg_.shape == NotchShape::Island && cfg_.position == NotchPosition::Right) ? (cfg_.island_top_offset + 6.0f) : 6.0f;
                    float pad_t = (cfg_.shape == NotchShape::Island && is_top_notch_position(cfg_.position)) ? (cfg_.island_top_offset + 6.0f) : 6.0f;
                    float pad_b = (cfg_.shape == NotchShape::Island && is_bottom_notch_position(cfg_.position)) ? (cfg_.island_top_offset + 6.0f) : 6.0f;
                    bool inside = (cx >= last_body_rect_.left - pad_l && cx <= last_body_rect_.right + pad_r &&
                                   cy >= last_body_rect_.top - pad_t && cy <= last_body_rect_.bottom + pad_b);
                    if (inside) {
                        cursor_in_body_ = true;
                        return 0;
                    }
                }
                set_expanded(false);
                return 0;
            }
            break;

        case WM_MOUSEMOVE: {
            if (!hovering_) {
                hovering_ = true;
                TRACKMOUSEEVENT tme{ sizeof(tme), TME_LEAVE, hwnd_, 0 };
                TrackMouseEvent(&tme);
            }
            float x_dip = static_cast<float>(static_cast<short>(LOWORD(lp))) / dpr_;
            float y_dip = static_cast<float>(static_cast<short>(HIWORD(lp))) / dpr_;

            NotchIdleMode cur_idle_mode = resolve_idle_mode();
            bool compact_now = (!expanded_ && cur_idle_mode == NotchIdleMode::Compact);
            float exp_pad_l = (expanded_ && cfg_.shape == NotchShape::Island && cfg_.position == NotchPosition::Left) ? (cfg_.island_top_offset + 6.0f) : 6.0f;
            float exp_pad_r = (expanded_ && cfg_.shape == NotchShape::Island && cfg_.position == NotchPosition::Right) ? (cfg_.island_top_offset + 6.0f) : 6.0f;
            float exp_pad_t = (expanded_ && cfg_.shape == NotchShape::Island && is_top_notch_position(cfg_.position)) ? (cfg_.island_top_offset + 6.0f) : 6.0f;
            float exp_pad_b = (expanded_ && cfg_.shape == NotchShape::Island && is_bottom_notch_position(cfg_.position)) ? (cfg_.island_top_offset + 6.0f) : 6.0f;
            bool in_body = compact_now
                ? is_cursor_at_compact_edge(x_dip, y_dip)
                : (x_dip >= last_body_rect_.left - exp_pad_l && x_dip <= last_body_rect_.right + exp_pad_r &&
                   y_dip >= last_body_rect_.top - exp_pad_t && y_dip <= last_body_rect_.bottom + exp_pad_b);
            if (in_body) {
                cursor_in_body_ = true;
                cancel_auto_collapse();
                if (!expanded_) {
                    if (cur_idle_mode == NotchIdleMode::QuickTodo || cur_idle_mode == NotchIdleMode::QuickNote) {
                        auto qhit = hit_test_notch_quick_capture(
                            shared_ ? shared_->dwrite_factory() : nullptr,
                            last_body_rect_, quick_capture_, todo_, notes_, x_dip, y_dip
                        );
                        if (qhit.zone != quick_capture_inter_.hovered || qhit.id != quick_capture_inter_.hovered_id) {
                            quick_capture_inter_.hovered = qhit.zone;
                            quick_capture_inter_.hovered_id = qhit.id;
                            request_render();
                        }
                        return 0;
                    }
                    auto ov_hit = hit_test_notch_idle_overlay(cur_idle_mode, last_body_rect_, water_toast_, prayer_toast_, x_dip, y_dip, &idle_notif_, idle_.ai_thinking);
                    if (ov_hit.zone != idle_ov_inter_.hovered) {
                        idle_ov_inter_.hovered = ov_hit.zone;
                        request_render();
                    }
                    // Interactive toasts (Water/Prayer/Notif/Pomo Alert) stay open on hover so user can click buttons;
                    // Visualizer on Media/Lyrics Idle also stays clickable to toggle play/pause directly.
                    bool block_hover_open = is_interactive_toast_mode(cur_idle_mode) ||
                        ov_hit.zone == NotchIdleOverlayHitZone::MediaVisualizerToggle;
                    if (!block_hover_open && control_.focus_mode != NotchFocusMode::Gaming &&
                        GetTickCount64() >= close_grace_until_ms_) {
                        if (compact_now) {
                            if (GetTickCount64() >= collapsed_at_ms_ + 220 && !compact_hover_timer_active_) {
                                SetTimer(hwnd_, kNotchCompactHoverTimerId, 100, nullptr);
                                compact_hover_timer_active_ = true;
                            }
                        } else {
                            if (cur_idle_mode == NotchIdleMode::PomoIdle) set_active_tab(3);
                            else if ((cur_idle_mode == NotchIdleMode::LyricsIdle || cur_idle_mode == NotchIdleMode::MediaIdle) && !cfg_.prevent_auto_open_media) {
                                if (ov_hit.zone == NotchIdleOverlayHitZone::AiThinkingBadge &&
                                    notch_tab_position(frame_state_.tab_order, kNotchAiChatTabId) >= 0) {
                                    set_active_tab(kNotchAiChatTabId);
                                } else {
                                    set_active_tab(0);
                                }
                            }
                            else apply_default_open_tab();
                            set_expanded(true);
                        }
                        return 0;
                    }
                }
            } else {
                if (idle_ov_inter_.hovered != NotchIdleOverlayHitZone::None) {
                    idle_ov_inter_.hovered = NotchIdleOverlayHitZone::None;
                    if (!expanded_) request_render();
                }
                if (compact_hover_timer_active_) {
                    KillTimer(hwnd_, kNotchCompactHoverTimerId);
                    compact_hover_timer_active_ = false;
                }
                if (cursor_in_body_) {
                    cursor_in_body_ = false;
                    if (expanded_) {
                        schedule_auto_collapse();
                    }
                }
            }

            if (expanded_) {
                if (anim_timer_active_ && std::abs(1.0f - anim_expand_.position) > 0.05f) {
                    return 0; // Skip expensive child-panel hit-testing while Notch is mid-expand/collapse
                }
                map_expanded_hit_point(x_dip, y_dip);
                if (frame_state_.settings_active) {
                    if (settings_inter_.dragging != NotchSettingsSlider::None) {
                        float r = settings_compute_slider_ratio(media_content_rect(), settings_inter_.dragging, x_dip);
                        if (settings_inter_.dragging == NotchSettingsSlider::TopOffset) {
                            cfg_.island_top_offset = std::round(6.0f + r * 10.0f);
                            anim_inset_.target = cfg_.island_top_offset;
                            start_anim_timer();
                        } else if (settings_inter_.dragging == NotchSettingsSlider::Transparency) {
                            cfg_.opacity = std::clamp(1.0f - r * 0.85f, 0.15f, 1.0f);
                            cfg_.surface_mode = (cfg_.opacity >= 0.96f && cfg_.blur <= 2.0f) ? NotchSurfaceMode::Solid
                                : (cfg_.opacity >= 0.66f ? NotchSurfaceMode::Glass : NotchSurfaceMode::Clear);
                        } else if (settings_inter_.dragging == NotchSettingsSlider::Blur) {
                            cfg_.blur = std::round(r * 100.0f);
                            cfg_.surface_mode = (cfg_.opacity >= 0.96f && cfg_.blur <= 2.0f) ? NotchSurfaceMode::Solid
                                : (cfg_.opacity >= 0.66f ? NotchSurfaceMode::Glass : NotchSurfaceMode::Clear);
                        } else if (settings_inter_.dragging == NotchSettingsSlider::SurfaceHue) {
                            settings_apply_hsl_slider(cfg_.custom_color, settings_.surface_picker, 0, r);
                        } else if (settings_inter_.dragging == NotchSettingsSlider::SurfaceLightness) {
                            settings_apply_hsl_slider(cfg_.custom_color, settings_.surface_picker, 1, r);
                        } else if (settings_inter_.dragging == NotchSettingsSlider::SurfaceSaturation) {
                            settings_apply_hsl_slider(cfg_.custom_color, settings_.surface_picker, 2, r);
                        } else if (settings_inter_.dragging == NotchSettingsSlider::TextHue) {
                            settings_apply_hsl_slider(cfg_.custom_text_color, settings_.text_picker, 0, r);
                        } else if (settings_inter_.dragging == NotchSettingsSlider::TextLightness) {
                            settings_apply_hsl_slider(cfg_.custom_text_color, settings_.text_picker, 1, r);
                        } else if (settings_inter_.dragging == NotchSettingsSlider::TextSaturation) {
                            settings_apply_hsl_slider(cfg_.custom_text_color, settings_.text_picker, 2, r);
                        }
                        request_render();
                        return 0;
                    }
                    auto sthit = hit_test_notch_settings_panel(media_content_rect(), cfg_, settings_, x_dip, y_dip);
                    if (sthit.zone != settings_inter_.hovered || sthit.index != settings_inter_.hovered_index) {
                        settings_inter_.hovered = sthit.zone;
                        settings_inter_.hovered_index = sthit.index;
                        request_render();
                    }
                } else if (frame_state_.notif_active) {
                    auto nhit = hit_test_notch_notif_panel(media_content_rect(), notifs_, x_dip, y_dip);
                    if (nhit.zone != notif_inter_.hovered || nhit.item_id != notif_inter_.hovered_item_id || nhit.app_name != notif_inter_.hovered_app) {
                        notif_inter_.hovered = nhit.zone;
                        notif_inter_.hovered_item_id = nhit.item_id;
                        notif_inter_.hovered_app = nhit.app_name;
                        request_render();
                    }
                } else if (frame_state_.current_tab_idx == kNotchAiChatTabId) {
                    auto ahit = hit_test_notch_ai_chat_panel(
                        shared_ ? shared_->dwrite_factory() : nullptr,
                        media_content_rect(), ai_chat_, x_dip, y_dip
                    );
                    if (ahit.zone != ai_chat_inter_.hovered || ahit.index != ai_chat_inter_.hovered_index || ahit.msg_id != ai_chat_inter_.hovered_key) {
                        ai_chat_inter_.hovered = ahit.zone;
                        ai_chat_inter_.hovered_index = ahit.index;
                        ai_chat_inter_.hovered_key = ahit.msg_id;
                        request_render();
                    }
                } else if (frame_state_.current_tab_idx == 10) {
                    if (prayer_inter_.dragging_volume) {
                        prayer_.settings.adzan_volume = static_cast<int>(std::round(compute_prayer_volume_ratio(media_content_rect(), x_dip) * 100.0f));
                        if (prayer_.settings.adzan_volume <= 0 && prayer_.audio_preview_playing) {
                            prayer_.audio_preview_playing = false;
                            emit_action("stop_adzan");
                        }
                        request_render();
                        return 0;
                    }
                    auto prhit = hit_test_notch_prayer_panel(media_content_rect(), prayer_, x_dip, y_dip, frame_state_.show_settings_button);
                    if (prhit.zone != prayer_inter_.hovered || prhit.index != prayer_inter_.hovered_index) {
                        prayer_inter_.hovered = prhit.zone;
                        prayer_inter_.hovered_index = prhit.index;
                        request_render();
                    }
                } else if (frame_state_.current_tab_idx == 9) {
                    auto whit = hit_test_notch_water_panel(media_content_rect(), water_, x_dip, y_dip);
                    if (whit.zone != water_inter_.hovered || whit.index != water_inter_.hovered_index) {
                        water_inter_.hovered = whit.zone;
                        water_inter_.hovered_index = whit.index;
                        request_render();
                    }
                } else if (frame_state_.current_tab_idx == 8) {
                    auto clhit = hit_test_notch_clipboard_panel(media_content_rect(), clip_, x_dip, y_dip);
                    if (clhit.zone != clip_inter_.hovered || clhit.item_id != clip_inter_.hovered_item_id) {
                        clip_inter_.hovered = clhit.zone;
                        clip_inter_.hovered_item_id = clhit.item_id;
                        request_render();
                    }
                } else if (frame_state_.current_tab_idx == 7) {
                    if (notes_inter_.dragging_row) {
                        float dx = x_dip - notes_inter_.drag_start_x;
                        if (std::abs(dx) > 5.0f) notes_inter_.has_dragged = true;
                        float max_s = notes_compute_max_scroll_x(media_content_rect(), notes_);
                        notes_.scroll_x = std::clamp(notes_inter_.scroll_start_x - dx, 0.0f, max_s);
                        notes_.scroll_target_x = notes_.scroll_x;
                        request_render();
                        return 0;
                    }
                    auto khit = hit_test_notch_notes_panel(media_content_rect(), notes_, x_dip, y_dip);
                    if (khit.zone != notes_inter_.hovered || khit.id != notes_inter_.hovered_id) {
                        notes_inter_.hovered = khit.zone;
                        notes_inter_.hovered_id = khit.id;
                        request_render();
                    }
                } else if (frame_state_.current_tab_idx == 6) {
                    if (mixer_inter_.dragging_master) {
                        int pct = static_cast<int>(std::round(compute_mixer_master_ratio(media_content_rect(), y_dip) * 100.0f));
                        if (pct != mixer_.master_volume_pct) {
                            mixer_.master_volume_pct = pct;
                            media_.volume_pct = pct;
                            control_.volume_pct = pct;
                            emit_action("set_master_volume", "", "", static_cast<double>(pct) / 100.0);
                            request_render();
                        }
                        return 0;
                    }
                    if (mixer_inter_.dragging_output_slider) {
                        int pct = static_cast<int>(std::round(compute_mixer_output_slider_ratio(media_content_rect(), x_dip) * 100.0f));
                        if (mixer_.device_view_input) {
                            if (pct != mixer_.mic_volume_pct) {
                                mixer_.mic_volume_pct = pct;
                                if (pct > 0) mixer_.mic_muted = false;
                                emit_action("set_mic_volume", "", "", static_cast<double>(pct) / 100.0);
                                request_render();
                            }
                        } else if (pct != mixer_.master_volume_pct) {
                            mixer_.master_volume_pct = pct;
                            media_.volume_pct = pct;
                            control_.volume_pct = pct;
                            emit_action("set_master_volume", "", "", static_cast<double>(pct) / 100.0);
                            request_render();
                        }
                        return 0;
                    }
                    if (mixer_inter_.dragging_app_index >= 0 && mixer_inter_.dragging_app_index < static_cast<int>(mixer_.sessions.size())) {
                        int pct = static_cast<int>(std::round(compute_mixer_app_ratio(media_content_rect(), x_dip) * 100.0f));
                        auto& s = mixer_.sessions[static_cast<size_t>(mixer_inter_.dragging_app_index)];
                        if (pct != s.volume_pct) {
                            s.volume_pct = pct;
                            s.muted = (pct == 0);
                            emit_action("set_app_volume", "", s.name, static_cast<double>(pct) / 100.0, s.muted, static_cast<uint32_t>(std::max(0, s.id)));
                            request_render();
                        }
                        return 0;
                    }
                    auto mhit = hit_test_notch_volume_mixer_panel(media_content_rect(), mixer_, x_dip, y_dip);
                    if (mhit.zone != mixer_inter_.hovered || mhit.index != mixer_inter_.hovered_index) {
                        mixer_inter_.hovered = mhit.zone;
                        mixer_inter_.hovered_index = mhit.index;
                        request_render();
                    }
                } else if (frame_state_.current_tab_idx == 5) {
                    auto yhit = hit_test_notch_sysmon_panel(media_content_rect(), sysmon_, x_dip, y_dip);
                    if (yhit.zone != sysmon_inter_.hovered || yhit.index != sysmon_inter_.hovered_index) {
                        sysmon_inter_.hovered = yhit.zone;
                        sysmon_inter_.hovered_index = yhit.index;
                        request_render();
                    }
                } else if (frame_state_.current_tab_idx == 4) {
                    if (shelf_inter_.dragging_file_pending) {
                        float dx = x_dip - shelf_inter_.drag_start_x;
                        float dy = y_dip - shelf_inter_.drag_start_y;
                        float dist2 = dx * dx + dy * dy;
                        if (shelf_inter_.drag_selected_group) {
                            if (dist2 >= 25.0f) {
                                begin_shelf_file_drag_out(true, -1);
                                return 0;
                            }
                            return 0;
                        }
                        float max_s = shelf_compute_max_scroll_x(media_content_rect(), shelf_);
                        bool trigger_drag_out =
                            (max_s <= 1.0f && dist2 >= 36.0f) ||
                            (std::abs(dy) >= 9.0f && std::abs(dy) >= std::abs(dx) * 0.75f) ||
                            (!shelf_is_point_in_file_row(media_content_rect(), x_dip, y_dip) && dist2 >= 36.0f);
                        if (trigger_drag_out) {
                            int target_id = shelf_inter_.drag_file_id;
                            begin_shelf_file_drag_out(false, target_id);
                            return 0;
                        }
                    }
                    if (shelf_inter_.dragging_row) {
                        float dx = x_dip - shelf_inter_.drag_start_x;
                        if (std::abs(dx) > 5.0f) shelf_inter_.has_dragged = true;
                        float max_s = shelf_compute_max_scroll_x(media_content_rect(), shelf_);
                        shelf_.scroll_x = std::clamp(shelf_inter_.scroll_start_x - dx, 0.0f, max_s);
                        shelf_.scroll_target_x = shelf_.scroll_x;
                        request_render();
                        return 0;
                    }
                    auto shit = hit_test_notch_dropshelf_panel(media_content_rect(), shelf_, x_dip, y_dip);
                    if (shit.zone != shelf_inter_.hovered || shit.file_id != shelf_inter_.hovered_file_id) {
                        shelf_inter_.hovered = shit.zone;
                        shelf_inter_.hovered_file_id = shit.file_id;
                        request_render();
                    }
                } else if (frame_state_.current_tab_idx == 3) {
                    auto phit = hit_test_notch_pomodoro_panel(media_content_rect(), pomo_, todo_, x_dip, y_dip);
                    if (phit.zone != pomo_inter_.hovered || phit.index != pomo_inter_.hovered_index) {
                        pomo_inter_.hovered = phit.zone;
                        pomo_inter_.hovered_index = phit.index;
                        request_render();
                    }
                } else if (frame_state_.current_tab_idx == 2) {
                    auto thit = hit_test_notch_todo_panel(media_content_rect(), todo_, x_dip, y_dip);
                    if (thit.zone != todo_inter_.hovered || thit.task_id != todo_inter_.hovered_task_id) {
                        todo_inter_.hovered = thit.zone;
                        todo_inter_.hovered_task_id = thit.task_id;
                        request_render();
                    }
                } else if (frame_state_.current_tab_idx == 1) {
                    auto chit = hit_test_notch_control_center_panel(media_content_rect(), control_, x_dip, y_dip);
                    if (control_inter_.dragging_brightness) {
                        D2D1_RECT_F mc = media_content_rect();
                        float l = mc.left + 12.0f;
                        float r = mc.right - 12.0f - 30.0f - 10.0f - 38.0f - 10.0f;
                        float ratio = std::clamp((x_dip - l) / std::max(1.0f, r - l), 0.0f, 1.0f);
                        control_.brightness_pct = static_cast<int>(std::round(ratio * 100.0f));
                        request_render();
                        return 0;
                    }
                    if (control_inter_.dragging_volume) {
                        D2D1_RECT_F mc = media_content_rect();
                        float l = mc.left + 12.0f;
                        float r = mc.right - 12.0f - 30.0f - 10.0f - 38.0f - 10.0f;
                        float ratio = std::clamp((x_dip - l) / std::max(1.0f, r - l), 0.0f, 1.0f);
                        int pct = static_cast<int>(std::round(ratio * 100.0f));
                        if (pct != control_.volume_pct) {
                            control_.volume_pct = pct;
                            media_.volume_pct = pct;
                            mixer_.master_volume_pct = pct;
                            emit_action("set_master_volume", "", "", static_cast<double>(pct) / 100.0);
                            request_render();
                        }
                        return 0;
                    }
                    if (chit.zone != control_inter_.hovered || chit.item_index != control_inter_.hovered_item_index) {
                        control_inter_.hovered = chit.zone;
                        control_inter_.hovered_item_index = chit.item_index;
                        request_render();
                    }
                } else {
                    auto hit = hit_test_notch_media_panel(
                        media_content_rect(), media_, media_inter_, x_dip, y_dip,
                        shared_ ? shared_->dwrite_factory() : nullptr
                    );
                    if (media_inter_.is_seeking) {
                        D2D1_RECT_F mc = media_content_rect();
                        float left_w = std::min(308.0f, std::max(250.0f, (mc.right - mc.left) * 0.50f));
                        float bar_l = mc.left + 14.0f + 38.0f;
                        float bar_r = mc.left + 14.0f + left_w - 40.0f;
                        media_inter_.seek_ratio = std::clamp((x_dip - bar_l) / std::max(1.0f, bar_r - bar_l), 0.0f, 1.0f);
                        media_.position_sec = static_cast<double>(media_inter_.seek_ratio) * media_.duration_sec;
                        request_render();
                        return 0;
                    }
                    if (media_inter_.is_dragging_volume) {
                        D2D1_RECT_F mc = media_content_rect();
                        float left_w = std::min(308.0f, std::max(250.0f, (mc.right - mc.left) * 0.50f));
                        float bar_l = mc.left + 14.0f + 22.0f;
                        float bar_r = mc.left + 14.0f + left_w - 2.0f;
                        float ratio = std::clamp((x_dip - bar_l) / std::max(1.0f, bar_r - bar_l), 0.0f, 1.0f);
                        int pct = static_cast<int>(std::round(ratio * 100.0f));
                        if (pct != media_.volume_pct) {
                            media_.volume_pct = pct;
                            control_.volume_pct = pct;
                            mixer_.master_volume_pct = pct;
                            emit_action("set_master_volume", "", "", static_cast<double>(pct) / 100.0);
                            request_render();
                        }
                        return 0;
                    }
                    if (hit.zone != media_inter_.hovered ||
                        hit.lyric_line_index != media_inter_.hovered_lyric_idx ||
                        hit.provider_item_index != media_inter_.hovered_provider_idx ||
                        hit.queue_item_index != media_inter_.hovered_queue_idx) {
                        media_inter_.hovered = hit.zone;
                        media_inter_.hovered_lyric_idx = hit.lyric_line_index;
                        media_inter_.hovered_provider_idx = hit.provider_item_index;
                        media_inter_.hovered_queue_idx = hit.queue_item_index;
                        request_render();
                    }
                }

                auto fhit = hit_test_notch_panel_frame(unscaled_expanded_body_rect(last_body_rect_), frame_state_, x_dip, y_dip);
                bool nav_hov = (fhit.zone == PanelFrameHitZone::BottomNavbar || fhit.zone == PanelFrameHitZone::BottomNavTab);
                bool need_repaint = (fhit.zone != frame_state_.hovered_zone) ||
                                    (fhit.tab_index != frame_state_.hovered_nav_tab);
                frame_state_.hovered_zone = fhit.zone;
                frame_state_.hovered_nav_tab = fhit.tab_index;
                if (nav_hov) {
                    bottom_nav_leave_at_ms_ = 0;
                    if (!frame_state_.bottom_nav_hovered) {
                        frame_state_.bottom_nav_hovered = true;
                        set_hit_region_for_state(true);
                        start_anim_timer();
                        need_repaint = true;
                    }
                } else if (frame_state_.bottom_nav_hovered && bottom_nav_leave_at_ms_ == 0) {
                    // 180ms grace delay matching PanelNavHeader.tsx:550 so moving across icons never flickers
                    bottom_nav_leave_at_ms_ = GetTickCount64() + 180;
                    start_anim_timer();
                }
                if (need_repaint) {
                    request_render();
                }
            }
            return 0;
        }

        case WM_MOUSELEAVE:
            hovering_ = false;
            cursor_in_body_ = false;
            if (idle_ov_inter_.hovered != NotchIdleOverlayHitZone::None) {
                idle_ov_inter_.hovered = NotchIdleOverlayHitZone::None;
                if (!expanded_) request_render();
            }
            if (quick_capture_inter_.hovered != NotchQuickCaptureHitZone::None) {
                quick_capture_inter_.hovered = NotchQuickCaptureHitZone::None;
                quick_capture_inter_.hovered_id = -1;
                if (!expanded_) request_render();
            }
            if (compact_hover_timer_active_) {
                KillTimer(hwnd_, kNotchCompactHoverTimerId);
                compact_hover_timer_active_ = false;
            }
            if (expanded_) {
                schedule_auto_collapse();
            }
            if (frame_state_.bottom_nav_hovered && bottom_nav_leave_at_ms_ == 0) {
                bottom_nav_leave_at_ms_ = GetTickCount64() + 180;
                start_anim_timer();
            }
            frame_state_.hovered_zone = PanelFrameHitZone::None;
            frame_state_.hovered_nav_tab = -1;
            if (media_inter_.hovered != NotchMediaHitZone::None || media_inter_.hovered_lyric_idx != -1) {
                media_inter_.hovered = NotchMediaHitZone::None;
                media_inter_.hovered_lyric_idx = -1;
                render_frame();
            }
            return 0;

        case WM_LBUTTONDOWN: {
            if (expanded_) {
                float x_dip = static_cast<float>(static_cast<short>(LOWORD(lp))) / dpr_;
                float y_dip = static_cast<float>(static_cast<short>(HIWORD(lp))) / dpr_;
                map_expanded_hit_point(x_dip, y_dip);
                pan_active_ = false;
                if (frame_state_.settings_active) {
                    auto sthit = hit_test_notch_settings_panel(media_content_rect(), cfg_, settings_, x_dip, y_dip);
                    if (sthit.zone == NotchSettingsHitZone::TopOffsetSlider) {
                        settings_inter_.dragging = NotchSettingsSlider::TopOffset;
                        cfg_.island_top_offset = std::round(6.0f + sthit.slider_ratio * 10.0f);
                        anim_inset_.target = cfg_.island_top_offset;
                        start_anim_timer();
                        SetCapture(hwnd_); render_frame(); return 0;
                    }
                    if (sthit.zone == NotchSettingsHitZone::TransparencySlider) {
                        settings_inter_.dragging = NotchSettingsSlider::Transparency;
                        cfg_.opacity = std::clamp(1.0f - sthit.slider_ratio * 0.85f, 0.15f, 1.0f);
                        cfg_.surface_mode = (cfg_.opacity >= 0.96f && cfg_.blur <= 2.0f) ? NotchSurfaceMode::Solid
                            : (cfg_.opacity >= 0.66f ? NotchSurfaceMode::Glass : NotchSurfaceMode::Clear);
                        SetCapture(hwnd_); render_frame(); return 0;
                    }
                    if (sthit.zone == NotchSettingsHitZone::BlurSlider) {
                        settings_inter_.dragging = NotchSettingsSlider::Blur;
                        cfg_.blur = std::round(sthit.slider_ratio * 100.0f);
                        cfg_.surface_mode = (cfg_.opacity >= 0.96f && cfg_.blur <= 2.0f) ? NotchSurfaceMode::Solid
                            : (cfg_.opacity >= 0.66f ? NotchSurfaceMode::Glass : NotchSurfaceMode::Clear);
                        SetCapture(hwnd_); render_frame(); return 0;
                    }
                    if (sthit.zone == NotchSettingsHitZone::ColorHueSlider ||
                        sthit.zone == NotchSettingsHitZone::ColorLightnessSlider ||
                        sthit.zone == NotchSettingsHitZone::ColorSaturationSlider) {
                        int ch = (sthit.zone == NotchSettingsHitZone::ColorHueSlider) ? 0
                            : (sthit.zone == NotchSettingsHitZone::ColorLightnessSlider ? 1 : 2);
                        if (sthit.picker_is_text) {
                            settings_inter_.dragging = (ch == 0) ? NotchSettingsSlider::TextHue : (ch == 1 ? NotchSettingsSlider::TextLightness : NotchSettingsSlider::TextSaturation);
                            settings_apply_hsl_slider(cfg_.custom_text_color, settings_.text_picker, ch, sthit.slider_ratio);
                        } else {
                            settings_inter_.dragging = (ch == 0) ? NotchSettingsSlider::SurfaceHue : (ch == 1 ? NotchSettingsSlider::SurfaceLightness : NotchSettingsSlider::SurfaceSaturation);
                            settings_apply_hsl_slider(cfg_.custom_color, settings_.surface_picker, ch, sthit.slider_ratio);
                        }
                        SetCapture(hwnd_); render_frame(); return 0;
                    }
                }
                if (!frame_state_.settings_active && !frame_state_.notif_active && frame_state_.current_tab_idx == 10 && prayer_.sub_view == NotchPrayerSubView::Reminders) {
                    auto prhit = hit_test_notch_prayer_panel(media_content_rect(), prayer_, x_dip, y_dip, frame_state_.show_settings_button);
                    if (prhit.zone == NotchPrayerHitZone::RemVolumeSlider) {
                        prayer_inter_.dragging_volume = true;
                        prayer_.settings.adzan_volume = static_cast<int>(std::round(prhit.slider_ratio * 100.0f));
                        if (prayer_.settings.adzan_volume <= 0 && prayer_.audio_preview_playing) {
                            prayer_.audio_preview_playing = false;
                            emit_action("stop_adzan");
                        }
                        SetCapture(hwnd_);
                        render_frame();
                        return 0;
                    }
                }
                if (!frame_state_.settings_active && !frame_state_.notif_active && frame_state_.current_tab_idx == 7 && notes_.editing_note_id < 0 &&
                    notes_is_point_in_cards_row(media_content_rect(), x_dip, y_dip)) {
                    auto khit = hit_test_notch_notes_panel(media_content_rect(), notes_, x_dip, y_dip);
                    if (khit.zone == NotchNotesHitZone::CardBody || khit.zone == NotchNotesHitZone::None) {
                        notes_inter_.dragging_row = true;
                        notes_inter_.has_dragged = false;
                        notes_inter_.drag_start_x = x_dip;
                        notes_inter_.scroll_start_x = notes_.scroll_x;
                        SetCapture(hwnd_);
                        return 0;
                    }
                } else if (!frame_state_.settings_active && !frame_state_.notif_active && frame_state_.current_tab_idx == 4 && !shelf_.show_settings &&
                           shelf_.transfer_mode == NotchShelfTransferMode::Idle && !shelf_.files.empty()) {
                    auto shit = hit_test_notch_dropshelf_panel(media_content_rect(), shelf_, x_dip, y_dip);
                    if (shit.zone == NotchShelfHitZone::ToolbarDragSelected) {
                        shelf_inter_.dragging_file_pending = true;
                        shelf_inter_.drag_selected_group = true;
                        shelf_inter_.drag_file_id = -1;
                        shelf_inter_.has_dragged = false;
                        shelf_inter_.drag_start_x = x_dip;
                        shelf_inter_.drag_start_y = y_dip;
                        SetCapture(hwnd_);
                        return 0;
                    }
                    if (shelf_is_point_in_file_row(media_content_rect(), x_dip, y_dip) &&
                        (shit.zone == NotchShelfHitZone::FileCardBody || shit.zone == NotchShelfHitZone::None)) {
                        shelf_inter_.dragging_row = true;
                        shelf_inter_.dragging_file_pending = (shit.zone == NotchShelfHitZone::FileCardBody);
                        shelf_inter_.drag_selected_group = false;
                        shelf_inter_.drag_file_id = (shit.zone == NotchShelfHitZone::FileCardBody) ? shit.file_id : -1;
                        shelf_inter_.has_dragged = false;
                        shelf_inter_.drag_start_x = x_dip;
                        shelf_inter_.drag_start_y = y_dip;
                        shelf_inter_.scroll_start_x = shelf_.scroll_x;
                        SetCapture(hwnd_);
                        return 0;
                    }
                } else if (!frame_state_.settings_active && !frame_state_.notif_active && frame_state_.current_tab_idx == 6) {
                    auto mhit = hit_test_notch_volume_mixer_panel(media_content_rect(), mixer_, x_dip, y_dip);
                    if (mhit.zone == NotchMixerHitZone::MasterCapsule) {
                        mixer_inter_.dragging_master = true;
                        int pct = static_cast<int>(std::round(mhit.slider_ratio * 100.0f));
                        mixer_.master_volume_pct = pct; media_.volume_pct = pct; control_.volume_pct = pct;
                        SetCapture(hwnd_); render_frame(); return 0;
                    }
                    if (mhit.zone == NotchMixerHitZone::OutputBottomSlider) {
                        mixer_inter_.dragging_output_slider = true;
                        int pct = static_cast<int>(std::round(mhit.slider_ratio * 100.0f));
                        if (mixer_.device_view_input) {
                            mixer_.mic_volume_pct = pct;
                            if (pct > 0) mixer_.mic_muted = false;
                        } else {
                            mixer_.master_volume_pct = pct; media_.volume_pct = pct; control_.volume_pct = pct;
                        }
                        SetCapture(hwnd_); render_frame(); return 0;
                    }
                    if (mhit.zone == NotchMixerHitZone::AppSlider && mhit.index >= 0 && mhit.index < static_cast<int>(mixer_.sessions.size())) {
                        mixer_inter_.dragging_app_index = mhit.index;
                        int pct = static_cast<int>(std::round(mhit.slider_ratio * 100.0f));
                        auto& s = mixer_.sessions[static_cast<size_t>(mhit.index)];
                        s.volume_pct = pct; s.muted = (pct == 0);
                        SetCapture(hwnd_); render_frame(); return 0;
                    }
                } else if (!frame_state_.settings_active && !frame_state_.notif_active && frame_state_.current_tab_idx == 1) {
                    auto chit = hit_test_notch_control_center_panel(media_content_rect(), control_, x_dip, y_dip);
                    if (chit.zone == NotchControlHitZone::BrightnessSlider) {
                        control_inter_.dragging_brightness = true;
                        control_.brightness_pct = static_cast<int>(std::round(chit.bar_ratio * 100.0f));
                        SetCapture(hwnd_);
                        render_frame();
                        return 0;
                    }
                    if (chit.zone == NotchControlHitZone::VolumeSlider) {
                        control_inter_.dragging_volume = true;
                        control_.volume_pct = static_cast<int>(std::round(chit.bar_ratio * 100.0f));
                        media_.volume_pct = control_.volume_pct;
                        SetCapture(hwnd_);
                        render_frame();
                        return 0;
                    }
                } else if (!frame_state_.settings_active && !frame_state_.notif_active && frame_state_.current_tab_idx == 0) {
                    auto hit = hit_test_notch_media_panel(
                        media_content_rect(), media_, media_inter_, x_dip, y_dip,
                        shared_ ? shared_->dwrite_factory() : nullptr
                    );
                    if (hit.zone == NotchMediaHitZone::SeekBar) {
                        media_inter_.is_seeking = true;
                        media_inter_.seek_ratio = hit.bar_ratio;
                        media_.position_sec = static_cast<double>(hit.bar_ratio) * media_.duration_sec;
                        SetCapture(hwnd_);
                        render_frame();
                        return 0;
                    }
                    if (hit.zone == NotchMediaHitZone::VolumeBar) {
                        media_inter_.is_dragging_volume = true;
                        media_.volume_pct = static_cast<int>(std::round(hit.bar_ratio * 100.0f));
                        control_.volume_pct = media_.volume_pct;
                        SetCapture(hwnd_);
                        render_frame();
                        return 0;
                    }
                }
                // Start manual click-and-drag tab swipe when not inside sliders/horizontal rows (1:1 PanelNavHeader.tsx:844-886)
                if (!is_tab_swipe_disabled()) {
                    pan_active_ = true;
                    pan_start_x_ = x_dip;
                    pan_start_y_ = y_dip;
                    SetCapture(hwnd_);
                }
            }
            return 0;
        }

        case WM_LBUTTONUP: {
            // Release mouse capture on EVERY exit (including early returns for Settings/Notifications/StatusBar/swipe)
            // so NotchWindow never hijacks clicks intended for the Taskbar or other windows.
            struct CaptureReleaseGuard {
                HWND target;
                ~CaptureReleaseGuard() {
                    if (target && GetCapture() == target) {
                        ReleaseCapture();
                    }
                }
            } capture_guard{ hwnd_ };

            float x_dip = static_cast<float>(static_cast<short>(LOWORD(lp))) / dpr_;
            float y_dip = static_cast<float>(static_cast<short>(HIWORD(lp))) / dpr_;
            if (expanded_) {
                map_expanded_hit_point(x_dip, y_dip);
            }

            if (notes_inter_.dragging_row) {
                bool dragged = notes_inter_.has_dragged;
                notes_inter_.dragging_row = false;
                notes_inter_.has_dragged = false;
                if (dragged) return 0; // Consumed as horizontal card swipe
            }
            if (shelf_inter_.dragging_row || shelf_inter_.dragging_file_pending) {
                bool dragged = shelf_inter_.has_dragged;
                shelf_inter_.dragging_row = false;
                shelf_inter_.dragging_file_pending = false;
                shelf_inter_.drag_selected_group = false;
                shelf_inter_.drag_file_id = -1;
                shelf_inter_.has_dragged = false;
                if (dragged) return 0; // Consumed as horizontal file row swipe
            }

            if (pan_active_) {
                pan_active_ = false;
                float dx = x_dip - pan_start_x_;
                float dy = y_dip - pan_start_y_;
                uint64_t now = GetTickCount64();
                if (expanded_ && !is_tab_swipe_disabled() && (now - last_swipe_ms_ >= 280) &&
                    std::abs(dx) > 35.0f && std::abs(dx) > std::abs(dy) * 1.1f) {
                    last_swipe_ms_ = now;
                    if (dx < 0.0f && frame_state_.has_next) {
                        set_active_tab(neighbor_tab(1));
                        return 0;
                    }
                    if (dx > 0.0f && frame_state_.has_prev) {
                        set_active_tab(neighbor_tab(-1));
                        return 0;
                    }
                }
            }

            if (media_inter_.is_seeking || media_inter_.is_dragging_volume ||
                control_inter_.dragging_brightness || control_inter_.dragging_volume ||
                mixer_inter_.dragging_master || mixer_inter_.dragging_output_slider || mixer_inter_.dragging_app_index >= 0 ||
                prayer_inter_.dragging_volume || settings_inter_.dragging != NotchSettingsSlider::None) {
                if (media_inter_.is_seeking && (live_media_enabled_ || media_control_cb_) && media_.has_media) {
                    dispatch_smtc_control(SmtcControlKind::Seek, media_.position_sec);
                }
                if (media_inter_.is_dragging_volume || control_inter_.dragging_volume ||
                    mixer_inter_.dragging_master || (mixer_inter_.dragging_output_slider && !mixer_.device_view_input)) {
                    emit_action("set_master_volume", "", "", static_cast<double>(control_.volume_pct) / 100.0);
                }
                if (mixer_inter_.dragging_output_slider && mixer_.device_view_input) {
                    emit_action("set_mic_volume", "", "", static_cast<double>(mixer_.mic_volume_pct) / 100.0);
                    if (!mixer_.mic_muted && mixer_.mic_volume_pct > 0) {
                        emit_action("set_mic_mute", "", "", 0.0, false);
                    }
                }
                if (control_inter_.dragging_brightness) {
                    emit_action("set_brightness", "", "", static_cast<double>(control_.brightness_pct));
                }
                if (mixer_inter_.dragging_app_index >= 0 && mixer_inter_.dragging_app_index < static_cast<int>(mixer_.sessions.size())) {
                    const auto& s = mixer_.sessions[static_cast<size_t>(mixer_inter_.dragging_app_index)];
                    emit_action("set_app_volume", "", s.name, static_cast<double>(s.volume_pct) / 100.0, s.muted, static_cast<uint32_t>(std::max(0, s.id)));
                }
                if (settings_inter_.dragging != NotchSettingsSlider::None) {
                    sync_config_to_host();
                }
                media_inter_.is_seeking = false;
                media_inter_.is_dragging_volume = false;
                control_inter_.dragging_brightness = false;
                control_inter_.dragging_volume = false;
                mixer_inter_.dragging_master = false;
                mixer_inter_.dragging_output_slider = false;
                mixer_inter_.dragging_app_index = -1;
                if (prayer_inter_.dragging_volume) {
                    sync_store_section_to_host("prayer");
                }
                prayer_inter_.dragging_volume = false;
                settings_inter_.dragging = NotchSettingsSlider::None;
                render_frame();
                return 0;
            }

            if (!expanded_) {
                NotchIdleMode cur_im = resolve_idle_mode();
                float hit_pad = (cur_im == NotchIdleMode::Compact) ? 1.0f : 4.0f;
                bool in_idle_body = (x_dip >= last_body_rect_.left - hit_pad && x_dip <= last_body_rect_.right + hit_pad &&
                                     y_dip >= last_body_rect_.top - hit_pad && y_dip <= last_body_rect_.bottom + hit_pad);
                if (!in_idle_body) {
                    if (is_quick_capture_active()) {
                        close_quick_capture();
                    }
                    return 0;
                }
                if (cur_im == NotchIdleMode::QuickTodo || cur_im == NotchIdleMode::QuickNote) {
                    auto qhit = hit_test_notch_quick_capture(
                        shared_ ? shared_->dwrite_factory() : nullptr,
                        last_body_rect_, quick_capture_, todo_, notes_, x_dip, y_dip
                    );
                    if (hwnd_) SetFocus(hwnd_);
                    switch (qhit.zone) {
                        case NotchQuickCaptureHitZone::CancelBtn:
                            close_quick_capture();
                            return 0;
                        case NotchQuickCaptureHitZone::SaveBtn:
                            commit_quick_capture();
                            return 0;
                        case NotchQuickCaptureHitZone::UndoBtn:
                            undo_quick_capture();
                            return 0;
                        case NotchQuickCaptureHitZone::OpenFullBtn: {
                            int target_tab = (cur_im == NotchIdleMode::QuickTodo) ? 2 : 7;
                            close_quick_capture();
                            set_active_tab(target_tab);
                            set_expanded(true);
                            return 0;
                        }
                        case NotchQuickCaptureHitZone::TodoDateChipClear:
                            if (quick_capture_.manual_preset < 0 && quick_capture_.nlp.has_date) {
                                quick_capture_.input_text = quick_capture_.nlp.clean_text;
                            }
                            quick_capture_.manual_preset = -1;
                            quick_capture_.custom_picker_open = false;
                            quick_capture_.manual_due_at_ms = 0;
                            quick_capture_.manual_has_time = false;
                            quick_capture_.manual_due_badge.clear();
                            quick_capture_.manual_due_time.clear();
                            quick_capture_.manual_chip_label.clear();
                            quick_capture_.manual_is_upcoming = false;
                            quick_capture_.nlp = parse_quick_todo_nlp(quick_capture_.input_text, is_id_ui());
                            set_hit_region_for_state(false);
                            update_spring_targets(false);
                            start_anim_timer();
                            return 0;
                        case NotchQuickCaptureHitZone::TodoSetTimeBtn:
                            quick_todo_toggle_custom_picker(quick_capture_, is_id_ui());
                            set_hit_region_for_state(false);
                            update_spring_targets(false);
                            start_anim_timer();
                            return 0;
                        case NotchQuickCaptureHitZone::TodoPickerDayPrev:
                            quick_todo_step_custom_picker(quick_capture_, -1, 0, is_id_ui());
                            render_frame();
                            return 0;
                        case NotchQuickCaptureHitZone::TodoPickerDayNext:
                            quick_todo_step_custom_picker(quick_capture_, 1, 0, is_id_ui());
                            render_frame();
                            return 0;
                        case NotchQuickCaptureHitZone::TodoPickerTimePrev:
                            quick_todo_step_custom_picker(quick_capture_, 0, -15, is_id_ui());
                            render_frame();
                            return 0;
                        case NotchQuickCaptureHitZone::TodoPickerTimeNext:
                            quick_todo_step_custom_picker(quick_capture_, 0, 15, is_id_ui());
                            render_frame();
                            return 0;
                        case NotchQuickCaptureHitZone::TodoRemindToggle:
                            quick_capture_.remind_10m = !quick_capture_.remind_10m;
                            render_frame();
                            return 0;
                        case NotchQuickCaptureHitZone::TodoPresetToday:
                        case NotchQuickCaptureHitZone::TodoPresetTomorrow:
                        case NotchQuickCaptureHitZone::TodoPresetWeekend: {
                            int preset = (qhit.zone == NotchQuickCaptureHitZone::TodoPresetToday) ? 0
                                : (qhit.zone == NotchQuickCaptureHitZone::TodoPresetTomorrow ? 1 : 2);
                            quick_todo_toggle_preset(quick_capture_, preset, is_id_ui());
                            set_hit_region_for_state(false);
                            update_spring_targets(false);
                            start_anim_timer();
                            return 0;
                        }
                        case NotchQuickCaptureHitZone::TodoRepeatChip:
                            quick_capture_.repeat_idx = std::clamp(qhit.id, 0, 4);
                            render_frame();
                            return 0;
                        case NotchQuickCaptureHitZone::TodoSavedRow:
                            if (qhit.id > 0) {
                                todo_toggle_item(todo_, qhit.id);
                                sync_store_section_to_host("todos");
                                if (settings_.sound_fx) emit_action("play_sound", "task_complete");
                                quick_capture_.auto_close_at_ms = GetTickCount64() + 5000;
                                render_frame();
                            }
                            return 0;
                        case NotchQuickCaptureHitZone::NoteColorDot:
                            quick_capture_.note_color_idx = std::clamp(qhit.id, 0, 3);
                            render_frame();
                            return 0;
                        case NotchQuickCaptureHitZone::NotePinToggle:
                            quick_capture_.note_pinned = !quick_capture_.note_pinned;
                            render_frame();
                            return 0;
                        case NotchQuickCaptureHitZone::NoteSavedRow:
                            if (qhit.id > 0) {
                                int nid = qhit.id;
                                close_quick_capture();
                                set_active_tab(7);
                                notes_.editing_note_id = nid;
                                notes_.focused_field = NotchNoteEditField::Body;
                                sync_frame_visibility();
                                set_expanded(true);
                                focus_notch_text_input();
                            }
                            return 0;
                        default:
                            quick_capture_.caret_visible = true;
                            render_frame();
                            return 0;
                    }
                }
                auto ov_hit = hit_test_notch_idle_overlay(cur_im, last_body_rect_, water_toast_, prayer_toast_, x_dip, y_dip, &idle_notif_, idle_.ai_thinking);
                if (cur_im == NotchIdleMode::MediaIdle || cur_im == NotchIdleMode::LyricsIdle) {
                    if (ov_hit.zone == NotchIdleOverlayHitZone::MediaVisualizerToggle) {
                        media_.is_playing = !media_.is_playing;
                        idle_.media_playing = media_.is_playing;
                        if (live_media_enabled_ || media_control_cb_) {
                            dispatch_smtc_control(SmtcControlKind::TogglePlayPause);
                        }
                        ensure_media_timer_state();
                        set_hit_region_for_state(false);
                        update_spring_targets(false);
                        start_anim_timer();
                        return 0;
                    }
                    if (ov_hit.zone == NotchIdleOverlayHitZone::AiThinkingBadge &&
                        notch_tab_position(frame_state_.tab_order, kNotchAiChatTabId) >= 0) {
                        set_active_tab(kNotchAiChatTabId);
                        set_expanded(true);
                        return 0;
                    }
                    if (!cfg_.prevent_auto_open_media) set_active_tab(0);
                    else apply_default_open_tab();
                    set_expanded(true);
                    return 0;
                }
                if (cur_im == NotchIdleMode::PomoIdle) {
                    set_active_tab(3);
                    set_expanded(true);
                    return 0;
                }
                if (cur_im == NotchIdleMode::PomoCompleteAlert) {
                    if (ov_hit.zone == NotchIdleOverlayHitZone::PomoAlertAcceptBtn) {
                        pomo_alert_.active = false;
                        pomo_.mode = pomo_alert_.finished_focus ? NotchPomoMode::ShortBreak : NotchPomoMode::Focus;
                        pomo_.total_sec = std::max(1, pomo_alert_.next_duration_min) * 60;
                        pomo_.remaining_sec = pomo_.total_sec;
                        pomo_.is_running = true;
                        idle_.pomodoro_active = pomo_.settings.show_idle_timer;
                        idle_.pomodoro_text = pomo_format_mmss(pomo_.remaining_sec);
                        sync_store_section_to_host("pomodoro");
                    } else if (ov_hit.zone == NotchIdleOverlayHitZone::PomoAlertSkipBtn) {
                        pomo_alert_.active = false;
                    } else {
                        pomo_alert_.active = false;
                        set_active_tab(3);
                        set_expanded(true);
                        return 0;
                    }
                    set_hit_region_for_state(false);
                    update_spring_targets(false);
                    start_anim_timer();
                    return 0;
                }
                if (cur_im == NotchIdleMode::WaterToast) {
                    if (ov_hit.zone == NotchIdleOverlayHitZone::WaterPrimaryBtn) {
                        if (water_toast_.kind == NotchWaterToastKind::StreakIncreased) {
                            water_toast_.kind = NotchWaterToastKind::None;
                            set_active_tab(9);
                            set_expanded(true);
                            return 0;
                        }
                        int amt = water_.settings.default_cup_ml;
                        if (water_toast_.kind == NotchWaterToastKind::StreakThreatened) {
                            int thresh = (water_.settings.daily_target_ml * water_.settings.streak_threshold_pct) / 100;
                            int rem = std::max(0, thresh - water_today_total_ml(water_));
                            if (rem > 0) amt = rem;
                        }
                        int prev_ml = water_today_total_ml(water_);
                        water_log_drink(water_, amt);
                        int next_ml = water_today_total_ml(water_);
                        emit_action("play_sound", (prev_ml < water_.settings.daily_target_ml && next_ml >= water_.settings.daily_target_ml) ? "streak_fanfare" : "water_drink");
                        sync_store_section_to_host("water");
                        show_water_toast(NotchWaterToastKind::Logged, amt, 4200);
                        return 0;
                    }
                    if (ov_hit.zone == NotchIdleOverlayHitZone::WaterSecondaryBtn) {
                        if (water_toast_.kind == NotchWaterToastKind::Logged && !water_.today_records.empty()) {
                            water_delete_record(water_, water_.today_records.front().id);
                            sync_store_section_to_host("water");
                        } else if (water_toast_.kind == NotchWaterToastKind::StreakThreatened && water_.freeze_count > 0) {
                            --water_.freeze_count;
                            sync_store_section_to_host("water");
                        }
                        water_toast_.kind = NotchWaterToastKind::None;
                        set_hit_region_for_state(false);
                        update_spring_targets(false);
                        start_anim_timer();
                        return 0;
                    }
                    water_toast_.kind = NotchWaterToastKind::None;
                    set_active_tab(9);
                    set_expanded(true);
                    return 0;
                }
                if (cur_im == NotchIdleMode::PrayerToast) {
                    emit_action("stop_adzan");
                    if (ov_hit.zone == NotchIdleOverlayHitZone::PrayerPrimaryBtn) {
                        if (prayer_toast_.is_prayer_time) {
                            prayer_.completed[static_cast<size_t>(std::clamp(prayer_toast_.prayer_index, 0, 4))] = true;
                            emit_action("play_sound", "task_complete");
                            sync_store_section_to_host("prayer");
                        }
                        prayer_toast_.active = false;
                        set_active_tab(10);
                        set_expanded(true);
                        return 0;
                    }
                    if (ov_hit.zone == NotchIdleOverlayHitZone::PrayerSecondaryBtn ||
                        ov_hit.zone == NotchIdleOverlayHitZone::PrayerMuteBtn) {
                        prayer_toast_.active = false;
                        set_hit_region_for_state(false);
                        update_spring_targets(false);
                        start_anim_timer();
                        return 0;
                    }
                    prayer_toast_.active = false;
                    set_active_tab(10);
                    set_expanded(true);
                    return 0;
                }
                if (cur_im == NotchIdleMode::NotifBanner) {
                    auto kind = idle_notif_.kind;
                    std::string notif_id = idle_notif_.notif_id;
                    std::string app_name = idle_notif_.app_name;
                    std::string aumid = idle_notif_.aumid;
                    uint32_t win_id = idle_notif_.windows_id;
                    bool can_open_app = idle_notif_.has_banner_open_app();

                    idle_notif_.kind = NotchIdleNotifKind::None;
                    idle_ov_inter_.hovered = NotchIdleOverlayHitZone::None;

                    if (ov_hit.zone == NotchIdleOverlayHitZone::NotifDismissBtn) {
                        if (!notif_id.empty()) {
                            auto& vec = notifs_.items;
                            vec.erase(std::remove_if(vec.begin(), vec.end(), [&](const NotchNotifItem& it) {
                                return it.raw_id == notif_id;
                            }), vec.end());
                            frame_state_.unread_notifs = notif_unread_count(notifs_);
                        }
                        if (!notif_id.empty() || win_id > 0) {
                            emit_action("dismiss_notification", notif_id, "", static_cast<double>(win_id));
                        }
                        close_grace_until_ms_ = GetTickCount64() + 300;
                        set_hit_region_for_state(false);
                        update_spring_targets(false);
                        ensure_media_timer_state();
                        start_anim_timer();
                        return 0;
                    }

                    if (ov_hit.zone == NotchIdleOverlayHitZone::NotifOpenAppBtn || can_open_app) {
                        if (!notif_id.empty()) {
                            for (auto& it : notifs_.items) {
                                if (it.raw_id == notif_id) { it.read = true; break; }
                            }
                            frame_state_.unread_notifs = notif_unread_count(notifs_);
                            emit_action("mark_notification_read", notif_id);
                        }
                        emit_action("activate_notification_app", app_name, aumid);
                        close_grace_until_ms_ = GetTickCount64() + 300;
                        set_hit_region_for_state(false);
                        update_spring_targets(false);
                        ensure_media_timer_state();
                        start_anim_timer();
                        return 0;
                    }

                    if (kind == NotchIdleNotifKind::Clipboard) {
                        set_active_tab(8);
                    } else if (kind == NotchIdleNotifKind::Reminder) {
                        set_active_tab(2);
                    } else if (kind == NotchIdleNotifKind::AiReady) {
                        ai_has_unread_reply_ = false;
                        set_active_tab(kNotchAiChatTabId);
                    } else {
                        frame_state_.settings_active = false;
                        frame_state_.notif_active = true;
                        frame_state_.title = tr("Notifikasi", "Notifications");
                        sync_frame_visibility();
                    }
                    set_expanded(true);
                    return 0;
                }
                if (cur_im == NotchIdleMode::NotifGreeting || cur_im == NotchIdleMode::NotifHud) {
                    idle_notif_.kind = NotchIdleNotifKind::None;
                    hud_.kind = NotchHudKind::None;
                    apply_default_open_tab();
                    set_expanded(true);
                    return 0;
                }
                apply_default_open_tab();
                set_expanded(true);
                return 0;
            }

            // PanelFrame navigation buttons (<, >, bottom navbar, status bar collapse)
            auto fhit = hit_test_notch_panel_frame(unscaled_expanded_body_rect(last_body_rect_), frame_state_, x_dip, y_dip);
            if (fhit.zone == PanelFrameHitZone::StatusBar) {
                close_grace_until_ms_ = GetTickCount64() + 550;
                cancel_auto_collapse();
                set_expanded(false);
                return 0;
            }
            if (fhit.zone == PanelFrameHitZone::Notifications) {
                if (frame_state_.notif_active) {
                    set_active_tab(frame_state_.current_tab_idx);
                } else {
                    capture_tab_transition_snapshot(-1.0f);
                    frame_state_.settings_active = false;
                    frame_state_.notif_active = true;
                    ai_chat_.input_focused = false;
                    ai_chat_.tall_expanded = false;
                    ai_chat_.model_dropdown_open = false;
                    todo_.composer_open = false;
                    todo_.editing_task_id = -1;
                    notes_.focused_field = NotchNoteEditField::None;
                    clip_.search_focused = false;
                    prayer_.search_focused = false;
                    settings_.weather_search_focused = false;
                    settings_.surface_picker.hex_focused = false;
                    settings_.text_picker.hex_focused = false;
                    release_notch_text_input_if_unfocused();
                    frame_state_.title = tr("Notifikasi", "Notifications");
                    notifs_.dnd_active = (control_.focus_mode == NotchFocusMode::Dnd);
                    emit_action("request_notch_data", "notifications");
                    sync_frame_visibility();
                    set_hit_region_for_state(true);
                    update_spring_targets(false);
                    start_anim_timer();
                    render_frame();
                }
                return 0;
            }
            if (fhit.zone == PanelFrameHitZone::Settings) {
                if (frame_state_.settings_active) {
                    set_active_tab(frame_state_.current_tab_idx);
                } else {
                    capture_tab_transition_snapshot(1.0f);
                    bool was_tall = frame_state_.notif_active || (frame_state_.current_tab_idx == kNotchAiChatTabId && ai_chat_.tall_expanded);
                    frame_state_.notif_active = false;
                    frame_state_.settings_active = true;
                    ai_chat_.input_focused = false;
                    ai_chat_.tall_expanded = false;
                    ai_chat_.model_dropdown_open = false;
                    todo_.composer_open = false;
                    todo_.editing_task_id = -1;
                    notes_.focused_field = NotchNoteEditField::None;
                    clip_.search_focused = false;
                    prayer_.search_focused = false;
                    release_notch_text_input_if_unfocused();
                    frame_state_.title = tr("Pengaturan", "Settings");
                    frame_state_.has_prev = true;
                    frame_state_.has_next = false;
                    sync_frame_visibility();
                    if (was_tall) set_hit_region_for_state(true);
                    update_spring_targets(false);
                    start_anim_timer();
                    render_frame();
                }
                return 0;
            }
            if (fhit.zone == PanelFrameHitZone::PrevTab && frame_state_.has_prev) {
                if (frame_state_.settings_active || frame_state_.notif_active) {
                    set_active_tab(frame_state_.current_tab_idx);
                } else {
                    set_active_tab(neighbor_tab(-1));
                }
                return 0;
            }
            if (fhit.zone == PanelFrameHitZone::NextTab && frame_state_.has_next) {
                set_active_tab(neighbor_tab(1));
                return 0;
            }
            if (fhit.zone == PanelFrameHitZone::BottomNavTab && fhit.tab_index >= 0) {
                if (fhit.tab_index == kNotchSettingsTabId) {
                    if (!frame_state_.settings_active) {
                        capture_tab_transition_snapshot(1.0f);
                        bool was_notif = frame_state_.notif_active;
                        frame_state_.notif_active = false;
                        frame_state_.settings_active = true;
                        frame_state_.title = tr("Pengaturan", "Settings");
                        frame_state_.has_prev = true;
                        frame_state_.has_next = false;
                        sync_frame_visibility();
                        if (was_notif) set_hit_region_for_state(true);
                        update_spring_targets(false);
                        start_anim_timer();
                        render_frame();
                    }
                } else if (fhit.tab_index == kNotchNotifTabId) {
                    set_active_tab(kNotchNotifTabId);
                } else {
                    set_active_tab(fhit.tab_index);
                }
                return 0;
            }

            if (frame_state_.settings_active) {
                auto sthit = hit_test_notch_settings_panel(media_content_rect(), cfg_, settings_, x_dip, y_dip);
                switch (sthit.zone) {
                    case NotchSettingsHitZone::OpenFullWindowBanner:
                        if (action_cb_) {
                            emit_action("open_settings_window", "appearance");
                        } else {
                            ShellExecuteW(nullptr, L"open", L"ms-settings:", nullptr, nullptr, SW_SHOWNORMAL);
                        }
                        return 0;
                    case NotchSettingsHitZone::ShapeNotchCard:
                        cfg_.shape = NotchShape::Notch; apply_config(cfg_); sync_config_to_host(); return 0;
                    case NotchSettingsHitZone::ShapeIslandCard:
                        cfg_.shape = NotchShape::Island; apply_config(cfg_); sync_config_to_host(); return 0;
                    case NotchSettingsHitZone::PositionBtn:
                        if (sthit.index >= 0 && sthit.index < 8) {
                            cfg_.position = static_cast<NotchPosition>(sthit.index);
                            update_window_placement();
                            apply_config(cfg_);
                            sync_config_to_host();
                        }
                        return 0;
                    case NotchSettingsHitZone::EarsSwitch:
                        if (cfg_.shape != NotchShape::Island) {
                            cfg_.ears_enabled = !cfg_.ears_enabled; apply_config(cfg_); sync_config_to_host();
                        }
                        return 0;
                    case NotchSettingsHitZone::ThemeSegBtn:
                        if (sthit.index == 0) cfg_.theme_mode = NotchThemeMode::Dark;
                        else if (sthit.index == 1) cfg_.theme_mode = NotchThemeMode::Light;
                        else cfg_.theme_mode = NotchThemeMode::Auto;
                        apply_config(cfg_); sync_config_to_host(); return 0;
                    case NotchSettingsHitZone::SurfacePresetBtn:
                        if (sthit.index == 0) { cfg_.surface_mode = NotchSurfaceMode::Solid; cfg_.opacity = 1.0f; cfg_.blur = 0.0f; }
                        else if (sthit.index == 1) { cfg_.surface_mode = NotchSurfaceMode::Glass; cfg_.opacity = 0.78f; cfg_.blur = 68.0f; }
                        else { cfg_.surface_mode = NotchSurfaceMode::Clear; cfg_.opacity = 0.54f; cfg_.blur = 45.0f; }
                        apply_config(cfg_); sync_config_to_host(); return 0;
                    case NotchSettingsHitZone::PreviewTabBtn:
                        if (sthit.index == 0) set_active_tab(1);      // Control Center
                        else if (sthit.index == 1) set_active_tab(5); // System Monitor
                        else set_active_tab(0);                       // Music
                        return 0;
                    case NotchSettingsHitZone::IdleSizeSegBtn:
                        settings_.idle_size_idx = std::clamp(sthit.index, 0, 2);
                        cfg_.idle_size_preset = static_cast<NotchSizePreset>(settings_.idle_size_idx);
                        apply_config(cfg_); sync_config_to_host(); return 0;
                    case NotchSettingsHitZone::TabSizeSegBtn: {
                        settings_.tab_size_idx = std::clamp(sthit.index, 0, 2);
                        NotchConfig next = cfg_;
                        next.tab_size_preset = static_cast<NotchSizePreset>(settings_.tab_size_idx);
                        apply_config(next); sync_config_to_host(); return 0;
                    }
                    case NotchSettingsHitZone::FontSizeSegBtn: {
                        static constexpr float kFontScales[3] = { 0.92f, 1.0f, 1.09f };
                        settings_.font_size_idx = std::clamp(sthit.index, 0, 2);
                        float sys_mult = settings_.follow_system_text_scale ? std::clamp(settings_.system_text_scale, 0.85f, 1.50f) : 1.0f;
                        notch_set_global_font_scale(kFontScales[settings_.font_size_idx] * sys_mult);
                        update_spring_targets(false);
                        start_anim_timer();
                        render_frame();
                        sync_config_to_host();
                        return 0;
                    }
                    case NotchSettingsHitZone::FollowTextScaleSwitch: {
                        static constexpr float kFontScales[3] = { 0.92f, 1.0f, 1.09f };
                        settings_.follow_system_text_scale = !settings_.follow_system_text_scale;
                        float sys_mult = settings_.follow_system_text_scale ? std::clamp(settings_.system_text_scale, 0.85f, 1.50f) : 1.0f;
                        notch_set_global_font_scale(kFontScales[std::clamp(settings_.font_size_idx, 0, 2)] * sys_mult);
                        update_spring_targets(false);
                        start_anim_timer();
                        render_frame();
                        sync_config_to_host();
                        return 0;
                    }
                    case NotchSettingsHitZone::IdleColorSwitch:
                        cfg_.custom_color_enabled = !cfg_.custom_color_enabled; apply_config(cfg_); sync_config_to_host(); return 0;
                    case NotchSettingsHitZone::IdleTextColorSwitch:
                        cfg_.custom_text_color_enabled = !cfg_.custom_text_color_enabled; apply_config(cfg_); sync_config_to_host(); return 0;
                    case NotchSettingsHitZone::ColorHexInput:
                        settings_.surface_picker.hex_focused = !sthit.picker_is_text;
                        settings_.text_picker.hex_focused = sthit.picker_is_text;
                        settings_.weather_search_focused = false;
                        if (sthit.picker_is_text) settings_.text_picker.hex_draft = normalize_hex_str(cfg_.custom_text_color, "#ffffff").substr(1);
                        else settings_.surface_picker.hex_draft = normalize_hex_str(cfg_.custom_color, "#0f172a").substr(1);
                        focus_notch_text_input(); render_frame(); return 0;
                    case NotchSettingsHitZone::ColorCopyBtn:
                        if (sthit.picker_is_text) settings_copy_hex_to_clipboard(cfg_.custom_text_color, settings_.text_picker, hwnd_);
                        else settings_copy_hex_to_clipboard(cfg_.custom_color, settings_.surface_picker, hwnd_);
                        render_frame(); return 0;
                    case NotchSettingsHitZone::ColorResetBtn:
                        if (sthit.picker_is_text) { cfg_.custom_text_color = "#ffffff"; settings_.text_picker.hex_draft = "ffffff"; }
                        else { cfg_.custom_color = "#0f172a"; settings_.surface_picker.hex_draft = "0f172a"; }
                        apply_config(cfg_); sync_config_to_host(); return 0;
                    case NotchSettingsHitZone::ColorCategoryBtn:
                        if (sthit.picker_is_text) settings_.text_picker.category_idx = std::clamp(sthit.index, 0, 3);
                        else settings_.surface_picker.category_idx = std::clamp(sthit.index, 0, 3);
                        render_frame(); return 0;
                    case NotchSettingsHitZone::ColorSwatchBtn:
                        if (sthit.picker_is_text) settings_apply_swatch(cfg_.custom_text_color, settings_.text_picker, true, sthit.index);
                        else settings_apply_swatch(cfg_.custom_color, settings_.surface_picker, false, sthit.index);
                        apply_config(cfg_); sync_config_to_host(); return 0;
                    case NotchSettingsHitZone::AnimSpeedSegBtn:
                        cfg_.anim_speed = (sthit.index == 0) ? NotchAnimSpeed::Smooth : (sthit.index == 2 ? NotchAnimSpeed::Bouncy : NotchAnimSpeed::Normal);
                        apply_config(cfg_); sync_config_to_host(); return 0;
                    case NotchSettingsHitZone::CloseDelaySegBtn:
                        settings_.close_delay_idx = std::clamp(sthit.index, 0, 3); render_frame(); sync_config_to_host(); return 0;
                    case NotchSettingsHitZone::AutoCompactSwitch:
                        settings_.auto_compact = !settings_.auto_compact;
                        if (!settings_.auto_compact) {
                            host_compact_override_ = false;
                        }
                        poll_auto_compact_state();
                        render_frame(); sync_config_to_host(); return 0;
                    case NotchSettingsHitZone::AutoCompactModeBtn:
                        settings_.auto_compact_maximized = (sthit.index == 1);
                        poll_auto_compact_state();
                        render_frame(); sync_config_to_host(); return 0;
                    case NotchSettingsHitZone::SoundFxSwitch:
                        settings_.sound_fx = !settings_.sound_fx;
                        render_frame(); sync_config_to_host();
                        if (settings_.sound_fx) emit_action("play_sound", "notification");
                        return 0;
                    case NotchSettingsHitZone::WeatherAccordionRow:
                        settings_.weather_expanded = !settings_.weather_expanded;
                        settings_.weather_search_focused = false;
                        release_notch_text_input_if_unfocused();
                        render_frame(); return 0;
                    case NotchSettingsHitZone::WeatherSearchBox:
                        settings_.weather_search_focused = true;
                        settings_.surface_picker.hex_focused = false;
                        settings_.text_picker.hex_focused = false;
                        focus_notch_text_input(); render_frame(); return 0;
                    case NotchSettingsHitZone::WeatherSearchClearBtn:
                        settings_.weather_search_query.clear(); render_frame(); return 0;
                    case NotchSettingsHitZone::WeatherResetAutoBtn:
                        settings_.weather_custom_city.clear();
                        settings_.weather_custom_admin.clear();
                        settings_.weather_expanded = false;
                        render_frame(); sync_config_to_host(); return 0;
                    case NotchSettingsHitZone::WeatherRestartOnboardingBtn:
                        settings_.weather_custom_city.clear();
                        settings_.weather_custom_admin.clear();
                        settings_.weather_expanded = false;
                        if (settings_.sound_fx) emit_action("play_sound", "task_complete");
                        render_frame(); sync_config_to_host(); emit_action("request_notch_data", "weather"); return 0;
                    case NotchSettingsHitZone::WeatherCityResultItem: {
                        const auto& cities = prayer_preset_cities();
                        if (sthit.index >= 0 && sthit.index < static_cast<int>(cities.size())) {
                            settings_.weather_custom_city = cities[static_cast<size_t>(sthit.index)].name;
                            settings_.weather_custom_admin = cities[static_cast<size_t>(sthit.index)].admin;
                            settings_.weather_expanded = false;
                            settings_.weather_search_focused = false;
                            settings_.weather_search_query.clear();
                            release_notch_text_input_if_unfocused();
                        }
                        render_frame(); sync_config_to_host(); emit_action("request_notch_data", "weather"); return 0;
                    }
                    case NotchSettingsHitZone::WeatherTempUnitBtn: {
                        bool next_f = (sthit.index == 1);
                        if (next_f != settings_.weather_temp_fahrenheit) {
                            settings_.weather_temp_fahrenheit = next_f;
                            // Convert current displayed temperature dynamically rather than replacing with hardcoded values
                            try {
                                int cur_v = std::stoi(frame_state_.weather_temp);
                                int conv = next_f
                                    ? static_cast<int>(std::round(static_cast<double>(cur_v) * 9.0 / 5.0 + 32.0))
                                    : static_cast<int>(std::round((static_cast<double>(cur_v) - 32.0) * 5.0 / 9.0));
                                frame_state_.weather_temp = std::to_string(conv) + "\xC2\xB0";
                            } catch (...) {}
                        }
                        render_frame(); sync_config_to_host(); emit_action("request_notch_data", "weather"); return 0;
                    }
                    case NotchSettingsHitZone::SystemTempUnitBtn:
                        settings_.system_temp_fahrenheit = (sthit.index == 1);
                        sysmon_.temp_fahrenheit = settings_.system_temp_fahrenheit;
                        render_frame(); sync_config_to_host(); return 0;
                    default:
                        settings_.surface_picker.hex_focused = false;
                        settings_.text_picker.hex_focused = false;
                        settings_.weather_search_focused = false;
                        release_notch_text_input_if_unfocused();
                        render_frame(); return 0;
                }
            }

            if (frame_state_.notif_active) {
                auto nhit = hit_test_notch_notif_panel(media_content_rect(), notifs_, x_dip, y_dip);
                switch (nhit.zone) {
                    case NotchNotifHitZone::FilterAll:
                        notifs_.filter_category = NotchNotifCategory::All; notifs_.filter_app.clear(); notifs_.list_scroll_y = 0.0f; render_frame(); return 0;
                    case NotchNotifHitZone::FilterUnread:
                        notifs_.filter_category = NotchNotifCategory::Unread; notifs_.list_scroll_y = 0.0f; render_frame(); return 0;
                    case NotchNotifHitZone::FilterReminder:
                        notifs_.filter_category = NotchNotifCategory::Reminder; notifs_.list_scroll_y = 0.0f; render_frame(); return 0;
                    case NotchNotifHitZone::FilterMessage:
                        notifs_.filter_category = NotchNotifCategory::Message; notifs_.list_scroll_y = 0.0f; render_frame(); return 0;
                    case NotchNotifHitZone::FilterSystem:
                        notifs_.filter_category = NotchNotifCategory::System; notifs_.list_scroll_y = 0.0f; render_frame(); return 0;
                    case NotchNotifHitZone::ClearAppFilterChip:
                    case NotchNotifHitZone::PerAppResetBtn:
                        notifs_.filter_app.clear(); notifs_.list_scroll_y = 0.0f; render_frame(); return 0;
                    case NotchNotifHitZone::MarkAllReadBtn:
                        notif_mark_all_read(notifs_);
                        frame_state_.unread_notifs = 0;
                        emit_action("mark_all_notifications_read");
                        render_frame(); return 0;
                    case NotchNotifHitZone::ClearAllBtn:
                        if (!notifs_.armed_clear_all) {
                            notifs_.armed_clear_all = true;
                            notifs_.armed_clear_until_ms = GetTickCount64() + 3000;
                        } else {
                            notifs_.armed_clear_all = false;
                            notifs_.items.clear();
                            frame_state_.unread_notifs = 0;
                            emit_action("clear_all_notifications");
                        }
                        render_frame(); return 0;
                    case NotchNotifHitZone::NotifItemDeleteBtn: {
                        std::string raw_dismiss_id;
                        for (const auto& it : notifs_.items) {
                            if (it.id == nhit.item_id) {
                                raw_dismiss_id = it.raw_id;
                                break;
                            }
                        }
                        notif_delete_item(notifs_, nhit.item_id);
                        frame_state_.unread_notifs = notif_unread_count(notifs_);
                        emit_action("dismiss_notification", raw_dismiss_id.empty() ? std::to_string(nhit.item_id) : raw_dismiss_id);
                        render_frame(); return 0;
                    }
                    case NotchNotifHitZone::NotifItemBody: {
                        bool is_reminder = false;
                        std::string app_to_activate;
                        std::string raw_read_id;
                        for (const auto& it : notifs_.items) {
                            if (it.id == nhit.item_id) {
                                if (it.category == NotchNotifCategory::Reminder) is_reminder = true;
                                app_to_activate = it.app_name;
                                raw_read_id = it.raw_id;
                            }
                        }
                        notif_mark_read(notifs_, nhit.item_id);
                        frame_state_.unread_notifs = notif_unread_count(notifs_);
                        emit_action("mark_notification_read", raw_read_id.empty() ? std::to_string(nhit.item_id) : raw_read_id);
                        if (is_reminder) {
                            set_active_tab(2); // Jump to To-Do List!
                        } else {
                            if (!app_to_activate.empty()) {
                                emit_action("activate_notification_app", app_to_activate);
                            }
                            render_frame();
                        }
                        return 0;
                    }
                    case NotchNotifHitZone::DndToggleCard:
                        notifs_.dnd_active = !notifs_.dnd_active;
                        control_.focus_mode = notifs_.dnd_active ? NotchFocusMode::Dnd : NotchFocusMode::Normal;
                        emit_action("toggle_dnd", "", "", 0.0, notifs_.dnd_active);
                        render_frame(); return 0;
                    case NotchNotifHitZone::PerAppRow:
                        notifs_.filter_app = (notifs_.filter_app == nhit.app_name) ? "" : nhit.app_name;
                        notifs_.list_scroll_y = 0.0f;
                        render_frame(); return 0;
                    case NotchNotifHitZone::PerAppMuteBtn:
                        notif_toggle_mute_app(notifs_, nhit.app_name);
                        emit_action("toggle_mute_notif_app", nhit.app_name);
                        render_frame(); return 0;
                    default:
                        return 0;
                }
            }

            if (frame_state_.current_tab_idx == kNotchAiChatTabId) {
                auto ahit = hit_test_notch_ai_chat_panel(
                    shared_ ? shared_->dwrite_factory() : nullptr,
                    media_content_rect(), ai_chat_, x_dip, y_dip
                );
                switch (ahit.zone) {
                    case NotchAiChatHitZone::ModelPill:
                        ai_chat_.model_dropdown_open = !ai_chat_.model_dropdown_open;
                        ai_chat_.input_focused = false;
                        ai_chat_.input_all_selected = false;
                        release_notch_text_input_if_unfocused();
                        render_frame(); return 0;
                    case NotchAiChatHitZone::ModelDropdownItem:
                        if (ahit.index >= 0 && ahit.index < static_cast<int>(ai_chat_.available_models.size())) {
                            const auto& opt = ai_chat_.available_models[static_cast<size_t>(ahit.index)];
                            ai_chat_.active_provider = opt.provider;
                            ai_chat_.active_model_id = opt.model_id;
                            ai_chat_.active_model_label = opt.label;
                            ai_chat_.using_gili_free = opt.is_free;
                            ai_chat_.model_dropdown_open = false;
                            emit_action("ai_chat_select_model", opt.provider, opt.model_id);
                        }
                        render_frame(); return 0;
                    case NotchAiChatHitZone::HistoryBtn:
                        ai_chat_.history_open = true;
                        ai_chat_.history_scroll_y = 0.0f;
                        ai_chat_.model_dropdown_open = false;
                        ai_chat_.input_focused = false;
                        ai_chat_.input_all_selected = false;
                        release_notch_text_input_if_unfocused();
                        render_frame(); return 0;
                    case NotchAiChatHitZone::HistoryBackBtn:
                        ai_chat_.history_open = false;
                        render_frame(); return 0;
                    case NotchAiChatHitZone::HistoryItem:
                        if (!ahit.extra_text.empty()) {
                            ai_chat_.history_open = false;
                            ai_chat_.is_streaming = false;
                            idle_.ai_thinking = false;
                            ai_has_unread_reply_ = false;
                            ai_chat_.scroll_y = 0.0f;
                            ai_chat_.scroll_target_y = 0.0f;
                            ai_chat_.auto_follow_bottom = true;
                            ensure_media_timer_state();
                            emit_action("ai_chat_select_conv", ahit.extra_text);
                        }
                        render_frame(); return 0;
                    case NotchAiChatHitZone::HistoryDeleteBtn:
                        if (!ahit.extra_text.empty()) {
                            emit_action("ai_chat_delete_conv", ahit.extra_text);
                        }
                        render_frame(); return 0;
                    case NotchAiChatHitZone::ModelDropdownManageBtn:
                    case NotchAiChatHitZone::PopOutBtn:
                    case NotchAiChatHitZone::SetupKeyBtn:
                        ai_chat_.model_dropdown_open = false;
                        ai_chat_.history_open = false;
                        ai_chat_.input_focused = false;
                        ai_chat_.input_all_selected = false;
                        release_notch_text_input_if_unfocused();
                        emit_action("open_ai_chat_hybrid", "", ai_chat_.input_text);
                        render_frame(); return 0;
                    case NotchAiChatHitZone::NewChatBtn:
                        ai_chat_.model_dropdown_open = false;
                        ai_chat_.history_open = false;
                        ai_chat_.is_streaming = false;
                        idle_.ai_thinking = false;
                        ai_has_unread_reply_ = false;
                        ai_chat_.messages.clear();
                        ai_chat_.scroll_y = 0.0f;
                        ai_chat_.scroll_target_y = 0.0f;
                        ai_chat_.auto_follow_bottom = true;
                        ai_chat_.error_banner.clear();
                        ensure_media_timer_state();
                        emit_action("ai_chat_new");
                        render_frame(); return 0;
                    case NotchAiChatHitZone::EmptyStarterChip:
                        ai_chat_.model_dropdown_open = false;
                        set_ai_chat_tall_expanded(true);
                        if (ahit.index == 0) {
                            std::string clip_txt = read_os_clipboard_utf8();
                            if (!clip_txt.empty()) {
                                ai_chat_.attached_clipboard = clip_txt;
                                ai_chat_.input_text = ai_chat_starter_prompt(0);
                                ai_chat_.input_cursor = ai_chat_.input_text.size();
                                send_ai_chat_prompt();
                                return 0;
                            }
                        }
                        ai_chat_.input_text = ai_chat_starter_prompt(ahit.index);
                        ai_chat_.input_cursor = ai_chat_.input_text.size();
                        ai_chat_.input_all_selected = false;
                        ai_chat_.input_focused = true;
                        ai_chat_.caret_anchor_ms = GetTickCount64();
                        focus_notch_text_input();
                        render_frame(); return 0;
                    case NotchAiChatHitZone::MessageCopyBtn:
                        if (ahit.index >= 0 && ahit.index < static_cast<int>(ai_chat_.messages.size())) {
                            const auto& m = ai_chat_.messages[static_cast<size_t>(ahit.index)];
                            if (notch_copy_text_to_clipboard(hwnd_, m.content)) {
                                clip_.ignore_next_clip_event = true;
                                last_clipboard_seq_ = GetClipboardSequenceNumber();
                                ai_chat_.copied_msg_id = m.id;
                                ai_chat_.copied_until_ms = GetTickCount64() + 1500;
                            }
                        }
                        render_frame(); return 0;
                    case NotchAiChatHitZone::CodeCopyBtn:
                        if (!ahit.extra_text.empty() && notch_copy_text_to_clipboard(hwnd_, ahit.extra_text)) {
                            clip_.ignore_next_clip_event = true;
                            last_clipboard_seq_ = GetClipboardSequenceNumber();
                            ai_chat_.copied_code_key = ahit.msg_id;
                            ai_chat_.copied_code_until_ms = GetTickCount64() + 1500;
                        }
                        render_frame(); return 0;
                    case NotchAiChatHitZone::RetryBtn:
                        ai_chat_.model_dropdown_open = false;
                        ai_chat_.auto_follow_bottom = true;
                        ai_chat_.is_streaming = true;
                        idle_.ai_thinking = true;
                        ai_has_unread_reply_ = false;
                        ensure_media_timer_state();
                        emit_action("ai_chat_retry");
                        start_anim_timer();
                        render_frame(); return 0;
                    case NotchAiChatHitZone::MarkdownLink:
                        if (!ahit.extra_text.empty()) {
                            emit_action("ai_chat_open_url", "", ahit.extra_text);
                        }
                        return 0;
                    case NotchAiChatHitZone::ActionCardBtn:
                        if (!ahit.extra_text.empty()) {
                            int tid = notch_tab_id_from_name(ahit.extra_text);
                            if (tid >= 0) {
                                set_active_tab(tid);
                            } else {
                                emit_action("ai_chat_open_tab", ahit.extra_text);
                            }
                        }
                        return 0;
                    case NotchAiChatHitZone::AttachClipboardBtn: {
                        ai_chat_.model_dropdown_open = false;
                        if (!ai_chat_.attached_clipboard.empty()) {
                            ai_chat_.attached_clipboard.clear();
                        } else {
                            std::string clip_txt = read_os_clipboard_utf8();
                            if (!clip_txt.empty()) {
                                notch_utf8_truncate_bytes(clip_txt, 4000);
                                ai_chat_.attached_clipboard = std::move(clip_txt);
                            }
                        }
                        ai_chat_.input_focused = true;
                        ai_chat_.input_cursor = ai_chat_.input_text.size();
                        ai_chat_.input_all_selected = false;
                        ai_chat_.caret_anchor_ms = GetTickCount64();
                        set_ai_chat_tall_expanded(true);
                        focus_notch_text_input();
                        render_frame(); return 0;
                    }
                    case NotchAiChatHitZone::ClearAttachBtn:
                        ai_chat_.attached_clipboard.clear();
                        render_frame(); return 0;
                    case NotchAiChatHitZone::InputBox:
                        ai_chat_.model_dropdown_open = false;
                        ai_chat_.input_focused = true;
                        ai_chat_.input_cursor = ai_chat_.input_text.size();
                        ai_chat_.input_all_selected = false;
                        ai_chat_.caret_anchor_ms = GetTickCount64();
                        set_ai_chat_tall_expanded(true);
                        focus_notch_text_input();
                        render_frame(); return 0;
                    case NotchAiChatHitZone::SendOrStopBtn:
                        ai_chat_.model_dropdown_open = false;
                        if (ai_chat_.is_streaming) {
                            ai_chat_.is_streaming = false;
                            idle_.ai_thinking = false;
                            ai_has_unread_reply_ = false;
                            ensure_media_timer_state();
                            emit_action("ai_chat_stop");
                            render_frame();
                        } else {
                            send_ai_chat_prompt();
                        }
                        return 0;
                    default:
                        ai_chat_.model_dropdown_open = false;
                        ai_chat_.input_focused = false;
                        ai_chat_.input_all_selected = false;
                        release_notch_text_input_if_unfocused();
                        render_frame(); return 0;
                }
            }

            if (frame_state_.current_tab_idx == 10) {
                auto prhit = hit_test_notch_prayer_panel(media_content_rect(), prayer_, x_dip, y_dip, frame_state_.show_settings_button);
                switch (prhit.zone) {
                    case NotchPrayerHitZone::HeaderPrevBtn:
                        if (frame_state_.has_prev) set_active_tab(neighbor_tab(-1));
                        return 0;
                    case NotchPrayerHitZone::HeaderNextBtn:
                        if (frame_state_.has_next) set_active_tab(neighbor_tab(1));
                        return 0;
                    case NotchPrayerHitZone::HeaderNotifBtn:
                        capture_tab_transition_snapshot(-1.0f);
                        frame_state_.settings_active = false;
                        frame_state_.notif_active = true;
                        frame_state_.title = tr("Notifikasi", "Notifications");
                        notifs_.dnd_active = (control_.focus_mode == NotchFocusMode::Dnd);
                        emit_action("request_notch_data", "notifications");
                        sync_frame_visibility();
                        set_hit_region_for_state(true);
                        update_spring_targets(false);
                        start_anim_timer();
                        render_frame(); return 0;
                    case NotchPrayerHitZone::HeaderLocationPill:
                        capture_tab_transition_snapshot(1.0f);
                        prayer_.sub_view = NotchPrayerSubView::Location;
                        prayer_.search_focused = false;
                        start_anim_timer();
                        render_frame(); return 0;
                    case NotchPrayerHitZone::HeaderRemindersPill:
                        capture_tab_transition_snapshot(1.0f);
                        prayer_.sub_view = NotchPrayerSubView::Reminders;
                        start_anim_timer();
                        render_frame(); return 0;
                    case NotchPrayerHitZone::HeaderSettingsBtn:
                        capture_tab_transition_snapshot(1.0f);
                        frame_state_.notif_active = false;
                        frame_state_.settings_active = true;
                        frame_state_.title = tr("Pengaturan", "Settings");
                        frame_state_.has_prev = true;
                        frame_state_.has_next = false;
                        sync_frame_visibility();
                        start_anim_timer();
                        render_frame(); return 0;
                    case NotchPrayerHitZone::HeaderSubBackBtn:
                        capture_tab_transition_snapshot(-1.0f);
                        prayer_.sub_view = NotchPrayerSubView::Main;
                        prayer_.search_focused = false;
                        prayer_.audio_preview_playing = false;
                        release_notch_text_input_if_unfocused();
                        start_anim_timer();
                        render_frame(); return 0;
                    case NotchPrayerHitZone::HeaderAllRemindersSwitch:
                        prayer_toggle_all_reminders(prayer_);
                        sync_store_section_to_host("prayer");
                        render_frame(); return 0;
                    case NotchPrayerHitZone::HeaderCalcMethodBtn:
                    case NotchPrayerHitZone::RemCalcMethodBtn:
                        prayer_set_calc_method(prayer_, prhit.index);
                        sync_store_section_to_host("prayer");
                        render_frame(); return 0;
                    case NotchPrayerHitZone::HeaderAutoGpsBtn:
                        prayer_.city_offset_min = 0;
                        prayer_select_city(prayer_, "Jakarta", 0, false);
                        release_notch_text_input_if_unfocused();
                        sync_store_section_to_host("prayer");
                        render_frame(); return 0;
                    case NotchPrayerHitZone::PrayerRowNotifBtn:
                    case NotchPrayerHitZone::RemPrayerSwitch:
                        prayer_toggle_single_notif(prayer_, prhit.index);
                        sync_store_section_to_host("prayer");
                        render_frame(); return 0;
                    case NotchPrayerHitZone::PrayerRowCompleteBtn:
                        prayer_toggle_completed(prayer_, prhit.index);
                        if (prhit.index >= 0 && prhit.index < 5 && prayer_.completed[static_cast<size_t>(prhit.index)]) {
                            emit_action("play_sound", "task_complete");
                        }
                        sync_store_section_to_host("prayer");
                        render_frame(); return 0;
                    case NotchPrayerHitZone::RemPreBeforeBtn: {
                        const int mins[4] = { 0, 5, 10, 15 };
                        if (prhit.index == 0) {
                            prayer_.settings.pre_reminder_enabled = false;
                            prayer_.settings.also_at_adzan = true;
                        } else if (prhit.index >= 1 && prhit.index < 4) {
                            prayer_.settings.pre_reminder_enabled = true;
                            prayer_.settings.pre_reminder_minutes = mins[prhit.index];
                        }
                        sync_store_section_to_host("prayer");
                        render_frame(); return 0;
                    }
                    case NotchPrayerHitZone::RemAlsoAtAdzanSwitch:
                        if (prayer_.settings.pre_reminder_enabled) {
                            prayer_.settings.also_at_adzan = !prayer_.settings.also_at_adzan;
                            sync_store_section_to_host("prayer");
                            render_frame();
                        }
                        return 0;
                    case NotchPrayerHitZone::RemTestAlertBtn: {
                        prayer_.audio_preview_playing = false;
                        emit_action("play_sound", "adzan", "", static_cast<double>(std::max(10, prayer_.settings.adzan_volume)));
                        auto st = prayer_compute_live_status(prayer_);
                        int pidx = std::clamp(st.next_idx, 0, 4);
                        show_prayer_toast(true, pidx, 0, 12000);
                        set_expanded(false);
                        render_frame(); return 0;
                    }
                    case NotchPrayerHitZone::RemPlayAudioBtn:
                        prayer_.audio_preview_playing = !prayer_.audio_preview_playing;
                        if (prayer_.audio_preview_playing) {
                            if (prayer_.settings.adzan_volume <= 0) prayer_.settings.adzan_volume = 70;
                            emit_action("play_sound", "adzan_preview", "", static_cast<double>(prayer_.settings.adzan_volume));
                        } else {
                            emit_action("stop_adzan");
                        }
                        render_frame(); return 0;
                    case NotchPrayerHitZone::LocSearchBox:
                        prayer_.search_focused = true; focus_notch_text_input(); render_frame(); return 0;
                    case NotchPrayerHitZone::LocSearchClearBtn:
                        prayer_.city_query.clear(); prayer_.search_scroll_y = 0.0f; prayer_.search_focused = true; focus_notch_text_input(); render_frame(); return 0;
                    case NotchPrayerHitZone::LocCityItem: {
                        const auto& cities = prayer_preset_cities();
                        if (prhit.index >= 0 && prhit.index < static_cast<int>(cities.size())) {
                            const auto& c = cities[static_cast<size_t>(prhit.index)];
                            prayer_.city_offset_min = c.offset_min;
                            prayer_select_city(prayer_, c.name, c.offset_min, true);
                            release_notch_text_input_if_unfocused();
                            sync_store_section_to_host("prayer");
                        } else if (prhit.index == -2) {
                            std::string custom_city = prayer_.city_query;
                            while (!custom_city.empty() && std::isspace(static_cast<unsigned char>(custom_city.front()))) custom_city.erase(custom_city.begin());
                            while (!custom_city.empty() && std::isspace(static_cast<unsigned char>(custom_city.back()))) custom_city.pop_back();
                            if (custom_city.size() >= 2) {
                                prayer_.city_offset_min = 0;
                                prayer_select_city(prayer_, custom_city, 0, true);
                                release_notch_text_input_if_unfocused();
                                sync_store_section_to_host("prayer");
                            }
                        }
                        render_frame(); return 0;
                    }
                    default:
                        prayer_.search_focused = false; release_notch_text_input_if_unfocused(); render_frame(); return 0;
                }
            }

            if (frame_state_.current_tab_idx == 9) {
                auto whit = hit_test_notch_water_panel(media_content_rect(), water_, x_dip, y_dip);
                switch (whit.zone) {
                    case NotchWaterHitZone::WaterCapsule:
                        water_.slosh_energy = std::min(1.8f, water_.slosh_energy + 0.9f);
                        render_frame(); return 0;
                    case NotchWaterHitZone::StreakPill:
                        capture_tab_transition_snapshot(1.0f);
                        water_.sub_view = NotchWaterSubView::Streak;
                        start_anim_timer();
                        render_frame(); return 0;
                    case NotchWaterHitZone::ReminderTogglePill:
                    case NotchWaterHitZone::SetReminderSwitch:
                        water_.settings.reminder_enabled = !water_.settings.reminder_enabled;
                        sync_store_section_to_host("water");
                        render_frame(); return 0;
                    case NotchWaterHitZone::CupMinusBtn:
                        water_adjust_cup(water_, -50);
                        sync_store_section_to_host("water");
                        render_frame(); return 0;
                    case NotchWaterHitZone::CupPlusBtn:
                        water_adjust_cup(water_, 50);
                        sync_store_section_to_host("water");
                        render_frame(); return 0;
                    case NotchWaterHitZone::DrinkBtn: {
                        int prev_ml = water_today_total_ml(water_);
                        water_log_drink(water_, water_.settings.default_cup_ml, false);
                        int next_ml = water_today_total_ml(water_);
                        emit_action("play_sound", (prev_ml < water_.settings.daily_target_ml && next_ml >= water_.settings.daily_target_ml) ? "streak_fanfare" : "water_drink");
                        sync_store_section_to_host("water");
                        render_frame(); return 0;
                    }
                    case NotchWaterHitZone::OpenHistoryBtn:
                        capture_tab_transition_snapshot(1.0f);
                        water_.sub_view = NotchWaterSubView::History;
                        start_anim_timer();
                        render_frame(); return 0;
                    case NotchWaterHitZone::OpenSettingsBtn:
                    case NotchWaterHitZone::HistoryOpenSettingsBtn:
                        capture_tab_transition_snapshot(1.0f);
                        water_.sub_view = NotchWaterSubView::Settings;
                        water_.confirm_reset = false;
                        start_anim_timer();
                        render_frame(); return 0;
                    case NotchWaterHitZone::SubBackBtn:
                        capture_tab_transition_snapshot(-1.0f);
                        water_.sub_view = NotchWaterSubView::Capsule;
                        water_.confirm_reset = false;
                        start_anim_timer();
                        render_frame(); return 0;
                    case NotchWaterHitZone::StreakScrollLeft:
                        water_.streak_scroll_target_x = std::max(0.0f, water_.streak_scroll_target_x - 150.0f);
                        render_frame(); return 0;
                    case NotchWaterHitZone::StreakScrollRight:
                        water_.streak_scroll_target_x = std::min(460.0f, water_.streak_scroll_target_x + 150.0f);
                        render_frame(); return 0;
                    case NotchWaterHitZone::HistoryTabWeek:
                        water_.history_show_logs = false;
                        render_frame(); return 0;
                    case NotchWaterHitZone::HistoryTabMonth:
                    case NotchWaterHitZone::HistoryDayBar:
                        water_.history_show_logs = true;
                        render_frame(); return 0;
                    case NotchWaterHitZone::HistoryAddManualBtn: {
                        int prev_ml = water_today_total_ml(water_);
                        water_log_drink(water_, 250, true);
                        int next_ml = water_today_total_ml(water_);
                        emit_action("play_sound", (prev_ml < water_.settings.daily_target_ml && next_ml >= water_.settings.daily_target_ml) ? "streak_fanfare" : "water_drink");
                        sync_store_section_to_host("water");
                        render_frame(); return 0;
                    }
                    case NotchWaterHitZone::HistoryDeleteRecordBtn:
                        water_delete_record(water_, whit.index);
                        sync_store_section_to_host("water");
                        render_frame(); return 0;
                    case NotchWaterHitZone::SettingsTabGeneral:
                        water_.settings_tab = NotchWaterSettingsTab::General; water_.confirm_reset = false;
                        render_frame(); return 0;
                    case NotchWaterHitZone::SettingsTabReminders:
                        water_.settings_tab = NotchWaterSettingsTab::Reminders; water_.confirm_reset = false;
                        render_frame(); return 0;
                    case NotchWaterHitZone::SettingsTabStreak:
                        water_.settings_tab = NotchWaterSettingsTab::StreakData;
                        render_frame(); return 0;
                    case NotchWaterHitZone::SetTargetMinus:
                        water_adjust_target(water_, -250);
                        sync_store_section_to_host("water");
                        render_frame(); return 0;
                    case NotchWaterHitZone::SetTargetPlus:
                        water_adjust_target(water_, 250);
                        sync_store_section_to_host("water");
                        render_frame(); return 0;
                    case NotchWaterHitZone::SetCupPreset: {
                        const int cups[4] = { 150, 250, 350, 500 };
                        if (whit.index >= 0 && whit.index < 4) water_.settings.default_cup_ml = cups[whit.index];
                        sync_store_section_to_host("water");
                        render_frame(); return 0;
                    }
                    case NotchWaterHitZone::SetUnitMl:
                        water_.settings.unit_oz = false; sync_store_section_to_host("water"); render_frame(); return 0;
                    case NotchWaterHitZone::SetUnitOz:
                        water_.settings.unit_oz = true; sync_store_section_to_host("water"); render_frame(); return 0;
                    case NotchWaterHitZone::SetIntervalPreset:
                        if (whit.index >= 0 && whit.index < 4) water_.settings.interval_idx = whit.index;
                        sync_store_section_to_host("water");
                        render_frame(); return 0;
                    case NotchWaterHitZone::SetDndFocusSwitch:
                        water_.settings.dnd_focus = !water_.settings.dnd_focus; sync_store_section_to_host("water"); render_frame(); return 0;
                    case NotchWaterHitZone::SetSnoozePreset:
                        if (whit.index >= 0 && whit.index < 3) water_.settings.snooze_idx = whit.index;
                        sync_store_section_to_host("water");
                        render_frame(); return 0;
                    case NotchWaterHitZone::SetThresholdSlider:
                        water_.settings.streak_threshold_pct += 10;
                        if (water_.settings.streak_threshold_pct > 100) water_.settings.streak_threshold_pct = 50;
                        sync_store_section_to_host("water");
                        render_frame(); return 0;
                    case NotchWaterHitZone::SetFreezeSwitch:
                        water_.settings.auto_use_freeze = !water_.settings.auto_use_freeze; sync_store_section_to_host("water"); render_frame(); return 0;
                    case NotchWaterHitZone::SetClearHistoryBtn:
                        water_.confirm_reset = true; render_frame(); return 0;
                    case NotchWaterHitZone::SetClearCancelBtn:
                        water_.confirm_reset = false; render_frame(); return 0;
                    case NotchWaterHitZone::SetClearConfirmBtn:
                        water_reset_all(water_); sync_store_section_to_host("water"); render_frame(); return 0;
                    default:
                        return 0;
                }
            }

            if (frame_state_.current_tab_idx == 8) {
                auto clhit = hit_test_notch_clipboard_panel(media_content_rect(), clip_, x_dip, y_dip);
                switch (clhit.zone) {
                    case NotchClipHitZone::SearchBox:
                        clip_.search_focused = true; focus_notch_text_input(); render_frame(); return 0;
                    case NotchClipHitZone::SearchClearBtn:
                        clip_.search_query.clear(); clip_.scroll_target_y = 0.0f; clip_.scroll_y = 0.0f; render_frame(); return 0;
                    case NotchClipHitZone::ClearAllBtn:
                        clip_.items.erase(
                            std::remove_if(clip_.items.begin(), clip_.items.end(),
                                [](const auto& it) { return !it.pinned; }),
                            clip_.items.end()
                        );
                        clip_.scroll_target_y = 0.0f; clip_.scroll_y = 0.0f; sync_store_section_to_host("clipboard"); render_frame(); return 0;
                    case NotchClipHitZone::ItemPinBtn:
                        clip_toggle_pin(clip_, clhit.item_id); sync_store_section_to_host("clipboard"); render_frame(); return 0;
                    case NotchClipHitZone::ItemDeleteBtn:
                        clip_delete_item(clip_, clhit.item_id); sync_store_section_to_host("clipboard"); render_frame(); return 0;
                    case NotchClipHitZone::ItemCopyOcrBtn:
                        clip_copy_item_to_os(clip_, clhit.item_id, true, hwnd_);
                        last_clipboard_seq_ = GetClipboardSequenceNumber();
                        render_frame(); return 0;
                    case NotchClipHitZone::ItemCopyBtn:
                    case NotchClipHitZone::ItemBody:
                        clip_copy_item_to_os(clip_, clhit.item_id, false, hwnd_);
                        last_clipboard_seq_ = GetClipboardSequenceNumber();
                        render_frame(); return 0;
                    default:
                        clip_.search_focused = false; release_notch_text_input_if_unfocused(); render_frame(); return 0;
                }
            }

            if (frame_state_.current_tab_idx == 7) {
                auto khit = hit_test_notch_notes_panel(media_content_rect(), notes_, x_dip, y_dip);
                switch (khit.zone) {
                    case NotchNotesHitZone::SearchBox:
                        notes_.focused_field = NotchNoteEditField::Search; focus_notch_text_input(); render_frame(); return 0;
                    case NotchNotesHitZone::SearchClearBtn:
                        notes_.search_query.clear(); notes_.scroll_x = 0.0f; render_frame(); return 0;
                    case NotchNotesHitZone::NewNoteBtn:
                        capture_tab_transition_snapshot(1.0f);
                        notes_create_new(notes_); sync_store_section_to_host("notes"); sync_frame_visibility(); focus_notch_text_input(); start_anim_timer(); render_frame(); return 0;
                    case NotchNotesHitZone::ToolbarScrollLeftBtn:
                    case NotchNotesHitZone::ScrollLeftBtn:
                        notes_.scroll_target_x = std::max(0.0f, notes_.scroll_target_x - 210.0f); start_anim_timer(); return 0;
                    case NotchNotesHitZone::ToolbarScrollRightBtn:
                    case NotchNotesHitZone::ScrollRightBtn:
                        notes_.scroll_target_x = std::min(notes_compute_max_scroll_x(media_content_rect(), notes_), notes_.scroll_target_x + 210.0f); start_anim_timer(); return 0;
                    case NotchNotesHitZone::CardPinBtn:
                    case NotchNotesHitZone::EditorPinBtn:
                        notes_toggle_pin(notes_, khit.id); sync_store_section_to_host("notes"); render_frame(); return 0;
                    case NotchNotesHitZone::CardDeleteBtn:
                    case NotchNotesHitZone::EditorDeleteBtn:
                        notes_request_delete(notes_, khit.id); sync_store_section_to_host("notes"); sync_frame_visibility(); render_frame(); return 0;
                    case NotchNotesHitZone::CardBody:
                        capture_tab_transition_snapshot(1.0f);
                        notes_.editing_note_id = khit.id; notes_.focused_field = NotchNoteEditField::Body; notes_.focused_check_idx = 0; sync_frame_visibility(); focus_notch_text_input(); start_anim_timer(); render_frame(); return 0;
                    case NotchNotesHitZone::EditorBackBtn:
                    case NotchNotesHitZone::EditorDoneBtn:
                        capture_tab_transition_snapshot(-1.0f);
                        sync_store_section_to_host("notes");
                        notes_.editing_note_id = -1; notes_.focused_field = NotchNoteEditField::None; notes_.focused_check_idx = -1; release_notch_text_input_if_unfocused(); sync_frame_visibility(); start_anim_timer(); render_frame(); return 0;
                    case NotchNotesHitZone::EditorCopyBtn:
                        notes_copy_active_to_clipboard(notes_, hwnd_); render_frame(); return 0;
                    case NotchNotesHitZone::EditorTitleBox:
                        notes_.focused_field = NotchNoteEditField::Title; focus_notch_text_input(); render_frame(); return 0;
                    case NotchNotesHitZone::EditorBodyBox:
                        notes_.focused_field = NotchNoteEditField::Body; focus_notch_text_input(); render_frame(); return 0;
                    case NotchNotesHitZone::EditorChecklistToggleItem:
                        if (auto* n = notes_find_by_id(notes_, notes_.editing_note_id)) {
                            if (khit.id >= 0 && khit.id < static_cast<int>(n->checklist.size())) {
                                n->checklist[static_cast<size_t>(khit.id)].checked = !n->checklist[static_cast<size_t>(khit.id)].checked;
                                sync_store_section_to_host("notes");
                            }
                        }
                        render_frame(); return 0;
                    case NotchNotesHitZone::EditorChecklistFocusText:
                        notes_.focused_field = NotchNoteEditField::Body;
                        notes_.focused_check_idx = khit.id;
                        focus_notch_text_input();
                        render_frame(); return 0;
                    case NotchNotesHitZone::FmtChecklistBtn:
                        if (auto* n = notes_find_by_id(notes_, notes_.editing_note_id)) { notes_toggle_checklist_mode(*n); sync_store_section_to_host("notes"); }
                        render_frame(); return 0;
                    case NotchNotesHitZone::FmtBulletBtn:
                        if (auto* n = notes_find_by_id(notes_, notes_.editing_note_id)) {
                            if (n->is_checklist) notes_toggle_checklist_mode(*n);
                            n->content += n->content.empty() ? "\u2022 " : "\n\u2022 ";
                            sync_store_section_to_host("notes");
                        }
                        render_frame(); return 0;
                    case NotchNotesHitZone::FmtBoldBtn:
                        if (auto* n = notes_find_by_id(notes_, notes_.editing_note_id)) {
                            n->content += n->content.empty() ? tr("**teks**", "**text**") : tr(" **teks**", " **text**");
                            sync_store_section_to_host("notes");
                        }
                        render_frame(); return 0;
                    case NotchNotesHitZone::FmtLinkBtn:
                        if (auto* n = notes_find_by_id(notes_, notes_.editing_note_id)) {
                            n->content += n->content.empty() ? "https://" : " https://";
                            sync_store_section_to_host("notes");
                        }
                        render_frame(); return 0;
                    case NotchNotesHitZone::ColorDotBtn:
                        if (auto* n = notes_find_by_id(notes_, notes_.editing_note_id)) { n->color_idx = khit.id; sync_store_section_to_host("notes"); }
                        render_frame(); return 0;
                    default:
                        if (notes_.editing_note_id >= 0 && notes_.focused_field != NotchNoteEditField::None) {
                            sync_store_section_to_host("notes");
                        }
                        notes_.focused_field = NotchNoteEditField::None; release_notch_text_input_if_unfocused(); render_frame(); return 0;
                }
            }

            if (frame_state_.current_tab_idx == 6) {
                auto mhit = hit_test_notch_volume_mixer_panel(media_content_rect(), mixer_, x_dip, y_dip);
                switch (mhit.zone) {
                    case NotchMixerHitZone::OutputCard:
                        capture_tab_transition_snapshot(1.0f);
                        mixer_.show_output_view = true; start_anim_timer(); render_frame(); return 0;
                    case NotchMixerHitZone::OutputBackBtn:
                        capture_tab_transition_snapshot(-1.0f);
                        mixer_.show_output_view = false; start_anim_timer(); render_frame(); return 0;
                    case NotchMixerHitZone::DeviceTabOutput:
                        mixer_.device_view_input = false; render_frame(); return 0;
                    case NotchMixerHitZone::DeviceTabInput:
                        mixer_.device_view_input = true; render_frame(); return 0;
                    case NotchMixerHitZone::OutputDeviceCard:
                        if (mhit.index >= 0 && mhit.index < static_cast<int>(mixer_.endpoints.size())) {
                            std::string ep_id = mixer_.endpoints[static_cast<size_t>(mhit.index)].id;
                            mixer_select_output_device(mixer_, mhit.index);
                            if (!ep_id.empty()) emit_action("select_audio_endpoint", ep_id);
                        }
                        render_frame(); return 0;
                    case NotchMixerHitZone::InputDeviceCard:
                        if (mhit.index >= 0 && mhit.index < static_cast<int>(mixer_.input_endpoints.size())) {
                            std::string ep_id = mixer_.input_endpoints[static_cast<size_t>(mhit.index)].id;
                            mixer_select_input_device(mixer_, mhit.index);
                            if (!ep_id.empty()) emit_action("select_audio_input_endpoint", ep_id);
                        }
                        render_frame(); return 0;
                    case NotchMixerHitZone::InputMicMuteBtn:
                        mixer_.mic_muted = !mixer_.mic_muted;
                        emit_action("set_mic_mute", "", "", 0.0, mixer_.mic_muted);
                        render_frame(); return 0;
                    case NotchMixerHitZone::OutputAddBluetoothCard:
                        ShellExecuteW(nullptr, L"open", L"ms-settings:bluetooth", nullptr, nullptr, SW_SHOWNORMAL); return 0;
                    case NotchMixerHitZone::MasterMuteBtn:
                        mixer_.master_muted = !mixer_.master_muted;
                        emit_action("set_master_mute", "", "", 0.0, mixer_.master_muted);
                        render_frame(); return 0;
                    case NotchMixerHitZone::OutputTestSoundBtn:
                        emit_action("play_sound", "audio_test"); return 0;
                    case NotchMixerHitZone::AppMuteBadge:
                        if (mhit.index >= 0 && mhit.index < static_cast<int>(mixer_.sessions.size())) {
                            auto& s = mixer_.sessions[static_cast<size_t>(mhit.index)];
                            s.muted = !s.muted;
                            bool bumped_vol = false;
                            if (!s.muted && s.volume_pct == 0) {
                                s.volume_pct = 50;
                                bumped_vol = true;
                            }
                            uint32_t pid_u32 = static_cast<uint32_t>(std::max(0, s.id));
                            emit_action("set_app_mute", "", s.name, static_cast<double>(s.volume_pct) / 100.0, s.muted, pid_u32);
                            if (bumped_vol) {
                                emit_action("set_app_volume", "", s.name, static_cast<double>(s.volume_pct) / 100.0, false, pid_u32);
                            }
                            render_frame();
                        }
                        return 0;
                    default:
                        return 0;
                }
            }

            if (frame_state_.current_tab_idx == 5) {
                auto yhit = hit_test_notch_sysmon_panel(media_content_rect(), sysmon_, x_dip, y_dip);
                if (yhit.zone == NotchSysHitZone::SubTabBtn && yhit.index >= 0 && yhit.index < 5) {
                    int prev_st = static_cast<int>(sysmon_.sub_tab);
                    if (yhit.index != prev_st) {
                        capture_tab_transition_snapshot(yhit.index > prev_st ? 1.0f : -1.0f);
                        sysmon_.sub_tab = static_cast<NotchSysSubTab>(yhit.index);
                        start_anim_timer();
                        render_frame();
                    }
                    return 0;
                }
                if (yhit.zone == NotchSysHitZone::SummaryCardCpu) { capture_tab_transition_snapshot(1.0f); sysmon_.sub_tab = NotchSysSubTab::Cpu; start_anim_timer(); render_frame(); return 0; }
                if (yhit.zone == NotchSysHitZone::SummaryCardGpu) { capture_tab_transition_snapshot(1.0f); sysmon_.sub_tab = NotchSysSubTab::Gpu; start_anim_timer(); render_frame(); return 0; }
                if (yhit.zone == NotchSysHitZone::SummaryCardWifi) { capture_tab_transition_snapshot(1.0f); sysmon_.sub_tab = NotchSysSubTab::Wifi; start_anim_timer(); render_frame(); return 0; }
                if (yhit.zone == NotchSysHitZone::SummaryCardMemory) { capture_tab_transition_snapshot(1.0f); sysmon_.sub_tab = NotchSysSubTab::Memory; start_anim_timer(); render_frame(); return 0; }
                return 0;
            }

            if (frame_state_.current_tab_idx == 4) {
                auto pick_files_native = [&]() {
                    std::vector<wchar_t> buf(32768, L'\0');
                    OPENFILENAMEW ofn{};
                    ofn.lStructSize = sizeof(ofn);
                    ofn.hwndOwner = hwnd_;
                    ofn.lpstrFile = buf.data();
                    ofn.nMaxFile = static_cast<DWORD>(buf.size());
                    ofn.lpstrFilter = is_id_ui() ? L"Semua File (*.*)\0*.*\0" : L"All Files (*.*)\0*.*\0";
                    ofn.Flags = OFN_ALLOWMULTISELECT | OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
                    file_dialog_open_ = true;
                    cancel_auto_collapse();
                    BOOL ok = GetOpenFileNameW(&ofn);
                    file_dialog_open_ = false;
                    expanded_opened_at_ms_ = GetTickCount64();
                    outside_mouse_was_down_ = false;
                    if (ok) {
                        auto to_utf8 = [](const std::wstring& w) {
                            if (w.empty()) return std::string{};
                            int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
                            std::string out(static_cast<size_t>(std::max(0, n)), '\0');
                            if (n > 0) WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), out.data(), n, nullptr, nullptr);
                            return out;
                        };
                        const wchar_t* p = buf.data();
                        std::wstring first = p;
                        p += first.size() + 1;
                        if (*p == L'\0') {
                            shelf_add_file_path(shelf_, to_utf8(first));
                        } else {
                            std::wstring sep = (!first.empty() && first.back() == L'\\') ? L"" : L"\\";
                            while (*p != L'\0') {
                                std::wstring fname = p;
                                shelf_add_file_path(shelf_, to_utf8(first + sep + fname));
                                p += fname.size() + 1;
                            }
                        }
                    }
                };
                auto shit = hit_test_notch_dropshelf_panel(media_content_rect(), shelf_, x_dip, y_dip);
                switch (shit.zone) {
                    case NotchShelfHitZone::EmptyChooseFiles:
                    case NotchShelfHitZone::AddFilesCard:
                        pick_files_native();
                        control_.stashed_files_count = static_cast<int>(shelf_.files.size());
                        idle_.shelf_count = static_cast<int>(shelf_.files.size());
                        sync_store_section_to_host("shelf");
                        render_frame();
                        return 0;
                    case NotchShelfHitZone::EmptyReceivePhone:
                    case NotchShelfHitZone::ToolbarReceivePhone:
                        capture_tab_transition_snapshot(1.0f);
                        clear_shelf_transfer_state();
                        shelf_.transfer_mode = NotchShelfTransferMode::Receive;
                        shelf_.transfer_remaining_sec = 300;
                        emit_action("start_shelf_receive");
                        start_anim_timer();
                        render_frame();
                        return 0;
                    case NotchShelfHitZone::ToolbarSendPhone:
                    case NotchShelfHitZone::FileCardSendBtn: {
                        capture_tab_transition_snapshot(1.0f);
                        clear_shelf_transfer_state();
                        shelf_.transfer_mode = NotchShelfTransferMode::Send;
                        shelf_.transfer_remaining_sec = 300;
                        JsonArray paths;
                        if (shit.zone == NotchShelfHitZone::FileCardSendBtn && shit.file_id >= 0) {
                            for (const auto& f : shelf_.files) {
                                if (f.id == shit.file_id && !f.path.empty()) {
                                    paths.push_back(JsonValue(f.path));
                                    break;
                                }
                            }
                        } else {
                            bool any_sel = (shelf_selected_count(shelf_) > 0);
                            for (const auto& f : shelf_.files) {
                                if ((!any_sel || f.selected) && !f.path.empty()) {
                                    paths.push_back(JsonValue(f.path));
                                }
                            }
                        }
                        JsonObject pl;
                        pl["paths"] = JsonValue(std::move(paths));
                        emit_action("start_shelf_send", "", "", 0.0, false, 0, JsonValue(std::move(pl)));
                        start_anim_timer();
                        render_frame();
                        return 0;
                    }
                    case NotchShelfHitZone::EmptySettingsBtn:
                    case NotchShelfHitZone::ToolbarSettingsBtn:
                        capture_tab_transition_snapshot(1.0f);
                        shelf_.show_settings = true;
                        start_anim_timer();
                        render_frame();
                        return 0;
                    case NotchShelfHitZone::ToolbarSelectAll:
                        shelf_toggle_select_all(shelf_);
                        render_frame();
                        return 0;
                    case NotchShelfHitZone::ToolbarDeleteOrClear:
                        shelf_delete_or_clear(shelf_);
                        control_.stashed_files_count = static_cast<int>(shelf_.files.size());
                        idle_.shelf_count = static_cast<int>(shelf_.files.size());
                        sync_store_section_to_host("shelf");
                        render_frame();
                        return 0;
                    case NotchShelfHitZone::ToolbarDragSelected: {
                        std::vector<std::string> sel_paths;
                        for (const auto& f : shelf_.files) {
                            if (f.selected && !f.path.empty()) sel_paths.push_back(f.path);
                        }
                        if (notch_copy_files_to_clipboard(hwnd_, sel_paths) && !shelf_.files.empty()) {
                            shelf_.copied_file_id = shelf_.files.front().id;
                            shelf_.copied_until_ms = GetTickCount64() + 1500;
                        }
                        render_frame();
                        return 0;
                    }
                    case NotchShelfHitZone::ScrollLeftBtn:
                        shelf_.scroll_target_x = std::max(0.0f, shelf_.scroll_target_x - 190.0f);
                        start_anim_timer();
                        return 0;
                    case NotchShelfHitZone::ScrollRightBtn:
                        shelf_.scroll_target_x = std::min(shelf_compute_max_scroll_x(media_content_rect(), shelf_), shelf_.scroll_target_x + 190.0f);
                        start_anim_timer();
                        return 0;
                    case NotchShelfHitZone::FileCardSelectCircle:
                        shelf_toggle_select(shelf_, shit.file_id);
                        render_frame();
                        return 0;
                    case NotchShelfHitZone::FileCardRemoveBtn:
                        shelf_remove_file(shelf_, shit.file_id);
                        control_.stashed_files_count = static_cast<int>(shelf_.files.size());
                        idle_.shelf_count = static_cast<int>(shelf_.files.size());
                        sync_store_section_to_host("shelf");
                        render_frame();
                        return 0;
                    case NotchShelfHitZone::FileCardExplorerBtn:
                        for (const auto& f : shelf_.files) {
                            if (f.id == shit.file_id && !f.path.empty()) {
                                int n = MultiByteToWideChar(CP_UTF8, 0, f.path.c_str(), static_cast<int>(f.path.size()), nullptr, 0);
                                std::wstring wpath(static_cast<size_t>(std::max(0, n)), L'\0');
                                if (n > 0) MultiByteToWideChar(CP_UTF8, 0, f.path.c_str(), static_cast<int>(f.path.size()), wpath.data(), n);
                                std::wstring arg = L"/select,\"" + wpath + L"\"";
                                ShellExecuteW(nullptr, L"open", L"explorer.exe", arg.c_str(), nullptr, SW_SHOWNORMAL);
                                break;
                            }
                        }
                        return 0;
                    case NotchShelfHitZone::FileCardBody:
                        if (shelf_selected_count(shelf_) > 0) {
                            shelf_toggle_select(shelf_, shit.file_id);
                        } else {
                            for (const auto& f : shelf_.files) {
                                if (f.id == shit.file_id && !f.path.empty()) {
                                    notch_copy_files_to_clipboard(hwnd_, { f.path });
                                    break;
                                }
                            }
                            shelf_.copied_file_id = shit.file_id;
                            shelf_.copied_until_ms = GetTickCount64() + 1500;
                        }
                        render_frame();
                        return 0;
                    case NotchShelfHitZone::SettingsBackBtn:
                        capture_tab_transition_snapshot(-1.0f);
                        shelf_.show_settings = false;
                        start_anim_timer();
                        render_frame();
                        return 0;
                    case NotchShelfHitZone::SettingsAutoRemoveToggle:
                        shelf_.settings.auto_remove_on_drop = !shelf_.settings.auto_remove_on_drop;
                        render_frame();
                        return 0;
                    case NotchShelfHitZone::SettingsOpenFolderBtn:
                        emit_action("open_shelf_folder");
                        return 0;
                    case NotchShelfHitZone::SettingsClearCacheBtn:
                        shelf_.settings.cache_cleared = true;
                        emit_action("clear_shelf_cache");
                        render_frame();
                        return 0;
                    case NotchShelfHitZone::TransferBackBtn:
                    case NotchShelfHitZone::TransferCancelBtn:
                        capture_tab_transition_snapshot(-1.0f);
                        clear_shelf_transfer_state();
                        emit_action("stop_shelf_transfer");
                        start_anim_timer();
                        render_frame();
                        return 0;
                    case NotchShelfHitZone::TransferCopyUrlBtn:
                        if (!shelf_.transfer_url.empty()) {
                            notch_copy_text_to_clipboard(hwnd_, shelf_.transfer_url);
                        }
                        shelf_.link_copied = true;
                        render_frame();
                        return 0;
                    default:
                        return 0;
                }
            }

            if (frame_state_.current_tab_idx == 3) {
                auto phit = hit_test_notch_pomodoro_panel(media_content_rect(), pomo_, todo_, x_dip, y_dip);
                switch (phit.zone) {
                    case NotchPomoHitZone::ModeFocus:
                        pomo_select_mode(pomo_, NotchPomoMode::Focus);
                        idle_.pomodoro_active = false;
                        sync_store_section_to_host("pomodoro");
                        render_frame();
                        return 0;
                    case NotchPomoHitZone::ModeShortBreak:
                        pomo_select_mode(pomo_, NotchPomoMode::ShortBreak);
                        idle_.pomodoro_active = false;
                        if (pomo_.settings.mute_notifs_on_focus) {
                            notifs_.dnd_active = false;
                            control_.focus_mode = NotchFocusMode::Normal;
                            emit_action("toggle_dnd", "", "", 0.0, false);
                        }
                        sync_store_section_to_host("pomodoro");
                        render_frame();
                        return 0;
                    case NotchPomoHitZone::ModeLongBreak:
                        pomo_select_mode(pomo_, NotchPomoMode::LongBreak);
                        idle_.pomodoro_active = false;
                        if (pomo_.settings.mute_notifs_on_focus) {
                            notifs_.dnd_active = false;
                            control_.focus_mode = NotchFocusMode::Normal;
                            emit_action("toggle_dnd", "", "", 0.0, false);
                        }
                        sync_store_section_to_host("pomodoro");
                        render_frame();
                        return 0;
                    case NotchPomoHitZone::OpenSettingsBtn:
                        capture_tab_transition_snapshot(1.0f);
                        pomo_.task_dropdown_open = false;
                        pomo_.show_settings = true;
                        start_anim_timer();
                        render_frame();
                        return 0;
                    case NotchPomoHitZone::TaskSelectorBtn:
                        pomo_.task_dropdown_open = !pomo_.task_dropdown_open;
                        render_frame();
                        return 0;
                    case NotchPomoHitZone::TaskDropdownItem:
                        pomo_.focused_task_id = phit.index;
                        pomo_.task_dropdown_open = false;
                        render_frame();
                        return 0;
                    case NotchPomoHitZone::OverlayBackdrop:
                        pomo_.task_dropdown_open = false;
                        render_frame();
                        return 0;
                    case NotchPomoHitZone::ResetBtn:
                        pomo_reset_session(pomo_);
                        idle_.pomodoro_active = false;
                        idle_.pomodoro_text = pomo_format_mmss(pomo_.remaining_sec);
                        if (pomo_.settings.mute_notifs_on_focus) {
                            notifs_.dnd_active = false;
                            control_.focus_mode = NotchFocusMode::Normal;
                            emit_action("toggle_dnd", "", "", 0.0, false);
                        }
                        sync_store_section_to_host("pomodoro");
                        render_frame();
                        return 0;
                    case NotchPomoHitZone::PlayPauseBtn:
                        pomo_.is_running = !pomo_.is_running;
                        idle_.pomodoro_active = pomo_.is_running && pomo_.settings.show_idle_timer;
                        idle_.pomodoro_text = pomo_format_mmss(pomo_.remaining_sec);
                        if (pomo_.settings.mute_notifs_on_focus) {
                            bool dnd_next = (pomo_.is_running && pomo_.mode == NotchPomoMode::Focus);
                            notifs_.dnd_active = dnd_next;
                            control_.focus_mode = dnd_next ? NotchFocusMode::Dnd : NotchFocusMode::Normal;
                            emit_action("toggle_dnd", "", "", 0.0, dnd_next);
                        }
                        sync_store_section_to_host("pomodoro");
                        render_frame();
                        return 0;
                    case NotchPomoHitZone::SkipBtn:
                        pomo_skip_session(pomo_);
                        idle_.pomodoro_active = pomo_.is_running && pomo_.settings.show_idle_timer;
                        idle_.pomodoro_text = pomo_format_mmss(pomo_.remaining_sec);
                        if (pomo_.settings.mute_notifs_on_focus) {
                            bool dnd_next = (pomo_.is_running && pomo_.mode == NotchPomoMode::Focus);
                            notifs_.dnd_active = dnd_next;
                            control_.focus_mode = dnd_next ? NotchFocusMode::Dnd : NotchFocusMode::Normal;
                            emit_action("toggle_dnd", "", "", 0.0, dnd_next);
                        }
                        sync_store_section_to_host("pomodoro");
                        render_frame();
                        return 0;
                    case NotchPomoHitZone::SettingsBackBtn:
                        capture_tab_transition_snapshot(-1.0f);
                        pomo_.show_settings = false;
                        start_anim_timer();
                        render_frame();
                        return 0;
                    case NotchPomoHitZone::SettingsResetDefaultBtn:
                        pomo_.settings = NotchPomoSettings{};
                        if (!pomo_.is_running) {
                            pomo_select_mode(pomo_, pomo_.mode);
                        }
                        sync_store_section_to_host("pomodoro");
                        render_frame();
                        return 0;
                    case NotchPomoHitZone::DurationMinus:
                        pomo_adjust_duration(pomo_, phit.index, -1);
                        sync_store_section_to_host("pomodoro");
                        render_frame();
                        return 0;
                    case NotchPomoHitZone::DurationPlus:
                        pomo_adjust_duration(pomo_, phit.index, 1);
                        sync_store_section_to_host("pomodoro");
                        render_frame();
                        return 0;
                    case NotchPomoHitZone::BehaviorToggle:
                        pomo_toggle_behavior(pomo_, phit.index);
                        idle_.pomodoro_active = pomo_.is_running && pomo_.settings.show_idle_timer;
                        sync_store_section_to_host("pomodoro");
                        render_frame();
                        return 0;
                    default:
                        return 0;
                }
            }

            if (frame_state_.current_tab_idx == 2) {
                auto thit = hit_test_notch_todo_panel(media_content_rect(), todo_, x_dip, y_dip);
                switch (thit.zone) {
                    case NotchTodoHitZone::FilterToday:
                        todo_.filter = NotchTodoFilter::Today; todo_.scroll_y = 0.0f; render_frame(); return 0;
                    case NotchTodoHitZone::FilterUpcoming:
                        todo_.filter = NotchTodoFilter::Upcoming; todo_.scroll_y = 0.0f; render_frame(); return 0;
                    case NotchTodoHitZone::FilterAll:
                        todo_.filter = NotchTodoFilter::All; todo_.scroll_y = 0.0f; render_frame(); return 0;
                    case NotchTodoHitZone::ComposerBox:
                        todo_.composer_open = true; focus_notch_text_input(); render_frame(); return 0;
                    case NotchTodoHitZone::ComposerCancel:
                        todo_.composer_open = false; todo_.composer_text.clear(); release_notch_text_input_if_unfocused(); render_frame(); return 0;
                    case NotchTodoHitZone::ComposerSubmit:
                        todo_add_from_composer(todo_); release_notch_text_input_if_unfocused(); sync_store_section_to_host("todos"); render_frame(); return 0;
                    case NotchTodoHitZone::ComposerPresetToday:
                        todo_.composer_due_preset = 0; render_frame(); return 0;
                    case NotchTodoHitZone::ComposerPresetTomorrow:
                        todo_.composer_due_preset = 1; render_frame(); return 0;
                    case NotchTodoHitZone::ComposerPresetNone:
                        todo_.composer_due_preset = 2; render_frame(); return 0;
                    case NotchTodoHitZone::ComposerPresetCalendar:
                        capture_tab_transition_snapshot(1.0f);
                        todo_open_calendar_for_task(todo_, -1); start_anim_timer(); render_frame(); return 0;
                    case NotchTodoHitZone::ComposerPresetRepeat:
                        todo_.composer_repeat = (todo_.composer_repeat + 1) % 4; render_frame(); return 0;
                    case NotchTodoHitZone::TaskCheckbox: {
                        todo_toggle_item(todo_, thit.task_id);
                        for (const auto& it : todo_.items) {
                            if (it.id == thit.task_id) {
                                if (it.completed) emit_action("play_sound", "task_complete");
                                break;
                            }
                        }
                        sync_store_section_to_host("todos");
                        render_frame(); return 0;
                    }
                    case NotchTodoHitZone::TaskPomodoroBtn:
                        pomo_.focused_task_id = thit.task_id;
                        pomo_select_mode(pomo_, NotchPomoMode::Focus);
                        pomo_.is_running = true;
                        idle_.pomodoro_active = pomo_.settings.show_idle_timer;
                        idle_.pomodoro_text = pomo_format_mmss(pomo_.remaining_sec);
                        sync_store_section_to_host("pomodoro");
                        set_active_tab(3);
                        return 0;
                    case NotchTodoHitZone::TaskReminderBtn:
                    case NotchTodoHitZone::TaskDueBadge:
                        capture_tab_transition_snapshot(1.0f);
                        todo_open_calendar_for_task(todo_, thit.task_id); start_anim_timer(); render_frame(); return 0;
                    case NotchTodoHitZone::TaskSnoozeBtn:
                        todo_snooze_one_hour(todo_, thit.task_id); sync_store_section_to_host("todos"); render_frame(); return 0;
                    case NotchTodoHitZone::TaskEditBtn:
                        for (const auto& it : todo_.items) {
                            if (it.id == thit.task_id) {
                                todo_.editing_task_id = it.id;
                                todo_.editing_text = it.text;
                                todo_.composer_open = false;
                                focus_notch_text_input();
                                break;
                            }
                        }
                        render_frame();
                        return 0;
                    case NotchTodoHitZone::TaskDeleteBtn:
                        todo_request_delete_item(todo_, thit.task_id); sync_store_section_to_host("todos"); render_frame(); return 0;
                    case NotchTodoHitZone::CompletedHeader:
                        todo_.show_completed = !todo_.show_completed; render_frame(); return 0;
                    case NotchTodoHitZone::CalBack:
                        capture_tab_transition_snapshot(-1.0f);
                        todo_.calendar.open = false; start_anim_timer(); render_frame(); return 0;
                    case NotchTodoHitZone::CalRemove:
                        capture_tab_transition_snapshot(-1.0f);
                        todo_save_calendar(todo_, true); sync_store_section_to_host("todos"); start_anim_timer(); render_frame(); return 0;
                    case NotchTodoHitZone::CalSave:
                        capture_tab_transition_snapshot(-1.0f);
                        todo_save_calendar(todo_, false); sync_store_section_to_host("todos"); start_anim_timer(); render_frame(); return 0;
                    case NotchTodoHitZone::CalPrevMonth:
                        if (--todo_.calendar.view_month < 1) { todo_.calendar.view_month = 12; --todo_.calendar.view_year; }
                        render_frame(); return 0;
                    case NotchTodoHitZone::CalNextMonth:
                        if (++todo_.calendar.view_month > 12) { todo_.calendar.view_month = 1; ++todo_.calendar.view_year; }
                        render_frame(); return 0;
                    case NotchTodoHitZone::CalDayCell:
                        todo_.calendar.sel_year = todo_.calendar.view_year;
                        todo_.calendar.sel_month = todo_.calendar.view_month;
                        todo_.calendar.sel_day = thit.day_value;
                        render_frame(); return 0;
                    case NotchTodoHitZone::CalPresetToday:
                        todo_calendar_apply_preset(todo_.calendar, 0); render_frame(); return 0;
                    case NotchTodoHitZone::CalPresetTomorrow:
                        todo_calendar_apply_preset(todo_.calendar, 1); render_frame(); return 0;
                    case NotchTodoHitZone::CalPresetWeekend:
                        todo_calendar_apply_preset(todo_.calendar, 2); render_frame(); return 0;
                    case NotchTodoHitZone::CalPresetNextWeek:
                        todo_calendar_apply_preset(todo_.calendar, 3); render_frame(); return 0;
                    case NotchTodoHitZone::CalStepMinus15:
                        todo_calendar_step_minutes(todo_.calendar, -15); render_frame(); return 0;
                    case NotchTodoHitZone::CalStepPlus15:
                        todo_calendar_step_minutes(todo_.calendar, 15); render_frame(); return 0;
                    case NotchTodoHitZone::CalRemindOnTime:
                        todo_.calendar.remind_on_time = !todo_.calendar.remind_on_time; render_frame(); return 0;
                    case NotchTodoHitZone::CalRemind10m:
                        todo_.calendar.remind_10m = !todo_.calendar.remind_10m; render_frame(); return 0;
                    case NotchTodoHitZone::CalRemind1h:
                        todo_.calendar.remind_1h = !todo_.calendar.remind_1h; render_frame(); return 0;
                    case NotchTodoHitZone::CalRepeatCycle:
                        todo_.calendar.repeat_idx = (todo_.calendar.repeat_idx + 1) % 4; render_frame(); return 0;
                    default:
                        if (todo_.editing_task_id >= 0) {
                            todo_commit_inline_edit(todo_);
                            sync_store_section_to_host("todos");
                            render_frame();
                        } else if (todo_.composer_open && todo_.composer_text.empty()) {
                            todo_.composer_open = false;
                            render_frame();
                        }
                        return 0;
                }
            }

            if (frame_state_.current_tab_idx == 1) {
                auto chit = hit_test_notch_control_center_panel(media_content_rect(), control_, x_dip, y_dip);
                switch (chit.zone) {
                    case NotchControlHitZone::OverlayBackdrop:
                        control_.mode_dropdown_open = false;
                        control_.power_menu_open = false;
                        control_.pending_power = NotchPendingPower::None;
                        render_frame();
                        return 0;
                    case NotchControlHitZone::WifiToggleIcon:
                        control_.wifi_on = !control_.wifi_on;
                        control_.wifi_connected = control_.wifi_on;
                        emit_action("toggle_wifi", "", "", 0.0, control_.wifi_on);
                        render_frame();
                        return 0;
                    case NotchControlHitZone::WifiOpenSubmenu:
                        capture_tab_transition_snapshot(1.0f);
                        control_.mode_dropdown_open = false;
                        control_.power_menu_open = false;
                        control_.active_submenu = NotchControlSubmenu::Wifi;
                        emit_action("request_notch_data", "control");
                        set_hit_region_for_state(true);
                        update_spring_targets(false);
                        start_anim_timer();
                        render_frame();
                        return 0;
                    case NotchControlHitZone::ModeQuickDndIcon:
                        control_.focus_mode = (control_.focus_mode == NotchFocusMode::Dnd) ? NotchFocusMode::Normal : NotchFocusMode::Dnd;
                        notifs_.dnd_active = (control_.focus_mode == NotchFocusMode::Dnd);
                        emit_action("toggle_dnd", "", "", 0.0, notifs_.dnd_active);
                        render_frame();
                        return 0;
                    case NotchControlHitZone::ModeOpenDropdown:
                        control_.power_menu_open = false;
                        control_.pending_power = NotchPendingPower::None;
                        control_.mode_dropdown_open = !control_.mode_dropdown_open;
                        render_frame();
                        return 0;
                    case NotchControlHitZone::ModeDropdownItem: {
                        const NotchFocusMode modes[4] = { NotchFocusMode::Normal, NotchFocusMode::Dnd, NotchFocusMode::Gaming, NotchFocusMode::Sleep };
                        if (chit.item_index >= 0 && chit.item_index < 4) {
                            NotchFocusMode prev = control_.focus_mode;
                            NotchFocusMode next = modes[chit.item_index];
                            control_.focus_mode = next;
                            if (next == NotchFocusMode::Sleep && prev != NotchFocusMode::Sleep) {
                                control_.saved_brightness_before_sleep = control_.brightness_pct;
                                control_.brightness_pct = 35;
                                emit_action("set_brightness", "", "", 35.0);
                            } else if (prev == NotchFocusMode::Sleep && next != NotchFocusMode::Sleep && control_.saved_brightness_before_sleep >= 0) {
                                control_.brightness_pct = control_.saved_brightness_before_sleep;
                                control_.saved_brightness_before_sleep = -1;
                                emit_action("set_brightness", "", "", static_cast<double>(control_.brightness_pct));
                            }
                            notifs_.dnd_active = (next == NotchFocusMode::Dnd || next == NotchFocusMode::Sleep);
                            emit_action("toggle_dnd", "", "", 0.0, notifs_.dnd_active);
                        }
                        control_.mode_dropdown_open = false;
                        render_frame();
                        return 0;
                    }
                    case NotchControlHitZone::BluetoothToggleIcon:
                        control_.bt_on = !control_.bt_on;
                        control_.bt_connected = control_.bt_on;
                        emit_action("toggle_bluetooth", "", "", 0.0, control_.bt_on);
                        render_frame();
                        return 0;
                    case NotchControlHitZone::BluetoothOpenSubmenu:
                        capture_tab_transition_snapshot(1.0f);
                        control_.mode_dropdown_open = false;
                        control_.power_menu_open = false;
                        control_.active_submenu = NotchControlSubmenu::Bluetooth;
                        emit_action("request_notch_data", "control");
                        set_hit_region_for_state(true);
                        update_spring_targets(false);
                        start_anim_timer();
                        render_frame();
                        return 0;
                    case NotchControlHitZone::HotspotTile:
                        control_.hotspot_on = !control_.hotspot_on;
                        emit_action("toggle_hotspot", "", "", 0.0, control_.hotspot_on);
                        render_frame();
                        return 0;
                    case NotchControlHitZone::LockBtn:
                        if (action_cb_) emit_action("power_action", "lock");
                        else LockWorkStation();
                        return 0;
                    case NotchControlHitZone::SleepBtn:
                        if (demo_mode_) {
                            show_idle_notif(NotchIdleNotifKind::System, "Gili Control", tr("Tidurkan PC", "Sleep PC"), tr("Dilewati pada mode pratinjau demo", "Skipped in demo preview mode"), false, 3200, false);
                            set_expanded(false);
                        } else if (action_cb_) {
                            emit_action("power_action", "sleep");
                        } else {
                            ShellExecuteW(nullptr, L"open", L"rundll32.exe", L"powrprof.dll,SetSuspendState 0,1,0", nullptr, SW_HIDE);
                        }
                        return 0;
                    case NotchControlHitZone::PowerBtn:
                        control_.mode_dropdown_open = false;
                        control_.power_menu_open = !control_.power_menu_open;
                        control_.pending_power = NotchPendingPower::None;
                        render_frame();
                        return 0;
                    case NotchControlHitZone::PowerRestartItem:
                        control_.pending_power = NotchPendingPower::Restart;
                        render_frame();
                        return 0;
                    case NotchControlHitZone::PowerShutdownItem:
                        control_.pending_power = NotchPendingPower::Shutdown;
                        render_frame();
                        return 0;
                    case NotchControlHitZone::PowerConfirmCancel:
                        control_.pending_power = NotchPendingPower::None;
                        render_frame();
                        return 0;
                    case NotchControlHitZone::PowerConfirmExecute: {
                        NotchPendingPower act = control_.pending_power;
                        control_.power_menu_open = false;
                        control_.pending_power = NotchPendingPower::None;
                        if (demo_mode_) {
                            show_idle_notif(NotchIdleNotifKind::System, "Gili Control",
                                act == NotchPendingPower::Restart ? tr("Mulai Ulang PC", "Restart PC") : tr("Matikan PC", "Shut Down PC"),
                                tr("Dilewati pada mode pratinjau demo", "Skipped in demo preview mode"), false, 3200, false);
                            set_expanded(false);
                        } else if (act == NotchPendingPower::Restart) {
                            if (action_cb_) emit_action("power_action", "restart");
                            else ShellExecuteW(nullptr, L"open", L"shutdown.exe", L"/r /t 0", nullptr, SW_HIDE);
                        } else if (act == NotchPendingPower::Shutdown) {
                            if (action_cb_) emit_action("power_action", "shutdown");
                            else ShellExecuteW(nullptr, L"open", L"shutdown.exe", L"/s /t 0", nullptr, SW_HIDE);
                        }
                        render_frame();
                        return 0;
                    }
                    case NotchControlHitZone::SubmenuRefreshBtn:
                        emit_action("request_notch_data", "control");
                        render_frame();
                        return 0;
                    case NotchControlHitZone::SnipBtn:
                        ShellExecuteW(nullptr, L"open", L"ms-screenclip:", nullptr, nullptr, SW_SHOWNORMAL);
                        return 0;
                    case NotchControlHitZone::ClipboardBtn:
                        set_active_tab(8);
                        return 0;
                    case NotchControlHitZone::TodoBtn:
                        set_active_tab(2);
                        return 0;
                    case NotchControlHitZone::FilesBtn:
                        set_active_tab(4);
                        return 0;
                    case NotchControlHitZone::VolumeMixerBtn:
                        set_active_tab(6);
                        return 0;
                    case NotchControlHitZone::SubmenuSettingsBtn:
                        ShellExecuteW(nullptr, L"open",
                            control_.active_submenu == NotchControlSubmenu::Wifi ? L"ms-settings:network-wifi" : L"ms-settings:bluetooth",
                            nullptr, nullptr, SW_SHOWNORMAL);
                        return 0;
                    case NotchControlHitZone::BrightnessModeBtn: {
                        NotchBrightnessMode prev_bm = control_.brightness_mode;
                        control_.brightness_mode = next_notch_brightness_mode(control_.brightness_mode);
                        bool want_night = (control_.brightness_mode == NotchBrightnessMode::Reading);
                        bool was_night = (prev_bm == NotchBrightnessMode::Reading);
                        if (want_night != was_night) {
                            emit_action("toggle_night_light", "", "", 0.0, want_night);
                        }
                        render_frame();
                        return 0;
                    }
                    case NotchControlHitZone::SubmenuBack:
                        capture_tab_transition_snapshot(-1.0f);
                        control_.active_submenu = NotchControlSubmenu::None;
                        update_spring_targets(false);
                        start_anim_timer();
                        render_frame();
                        return 0;
                    case NotchControlHitZone::SubmenuToggleSwitch:
                        if (control_.active_submenu == NotchControlSubmenu::Wifi) {
                            control_.wifi_on = !control_.wifi_on;
                            control_.wifi_connected = control_.wifi_on;
                            emit_action("toggle_wifi", "", "", 0.0, control_.wifi_on);
                        } else if (control_.active_submenu == NotchControlSubmenu::Bluetooth) {
                            control_.bt_on = !control_.bt_on;
                            control_.bt_connected = control_.bt_on;
                            emit_action("toggle_bluetooth", "", "", 0.0, control_.bt_on);
                        }
                        render_frame();
                        return 0;
                    case NotchControlHitZone::SubmenuItemRow:
                        if (control_.active_submenu == NotchControlSubmenu::Wifi && chit.item_index >= 0 && chit.item_index < static_cast<int>(control_.wifi_networks.size())) {
                            bool was_conn = control_.wifi_networks[static_cast<size_t>(chit.item_index)].is_connected;
                            for (auto& n : control_.wifi_networks) n.is_connected = false;
                            if (!was_conn) {
                                control_.wifi_networks[static_cast<size_t>(chit.item_index)].is_connected = true;
                                control_.wifi_connected = true;
                                control_.wifi_name = control_.wifi_networks[static_cast<size_t>(chit.item_index)].ssid;
                                emit_action("connect_wifi", control_.wifi_name);
                            } else {
                                control_.wifi_connected = false;
                                emit_action("disconnect_wifi");
                            }
                            render_frame();
                        } else if (control_.active_submenu == NotchControlSubmenu::Bluetooth && chit.item_index >= 0 && chit.item_index < static_cast<int>(control_.bt_devices.size())) {
                            auto& dev = control_.bt_devices[static_cast<size_t>(chit.item_index)];
                            emit_action("open_bluetooth_settings", dev.name, "", 0.0, !dev.is_connected);
                            render_frame();
                        }
                        return 0;
                    default:
                        return 0;
                }
            }

            auto hit = hit_test_notch_media_panel(
                media_content_rect(), media_, media_inter_, x_dip, y_dip,
                shared_ ? shared_->dwrite_factory() : nullptr
            );
            switch (hit.zone) {
                case NotchMediaHitZone::PlayPause:
                    stop_queue_replay();
                    media_.is_playing = !media_.is_playing;
                    idle_.media_playing = media_.is_playing;
                    if (live_media_enabled_ || media_control_cb_) {
                        dispatch_smtc_control(SmtcControlKind::TogglePlayPause);
                    }
                    ensure_media_timer_state();
                    render_frame();
                    return 0;
                case NotchMediaHitZone::Prev:
                    stop_queue_replay();
                    if (live_media_enabled_ || media_control_cb_) {
                        dispatch_smtc_control(SmtcControlKind::Prev);
                    } else {
                        media_.position_sec = std::max(0.0, media_.position_sec - 6.0);
                    }
                    render_frame();
                    return 0;
                case NotchMediaHitZone::Next:
                    stop_queue_replay();
                    if (live_media_enabled_ || media_control_cb_) {
                        dispatch_smtc_control(SmtcControlKind::Next);
                    } else if (media_.duration_sec > 0.0) {
                        media_.position_sec = std::fmod(media_.position_sec + 6.0, media_.duration_sec);
                    }
                    render_frame();
                    return 0;
                case NotchMediaHitZone::ToggleLyrics:
                    capture_tab_transition_snapshot(0.0f);
                    media_.show_lyrics = !media_.show_lyrics;
                    media_.provider_dropdown_open = false;
                    start_anim_timer();
                    render_frame();
                    return 0;
                case NotchMediaHitZone::ToggleMiniPlayer:
                    media_.miniplayer_open = !media_.miniplayer_open;
                    media_.provider_dropdown_open = false;
                    emit_action("toggle_miniplayer", "", "", 0.0, media_.miniplayer_open);
                    render_frame();
                    return 0;
                case NotchMediaHitZone::LyricsOffsetMinus:
                    media_.lyrics_offset_sec = std::clamp(std::round((media_.lyrics_offset_sec - 0.2) * 10.0) / 10.0, -5.0, 5.0);
                    if (!media_.title.empty()) emit_action("set_lyrics_offset", media_.title, media_.artist, media_.lyrics_offset_sec);
                    render_frame();
                    return 0;
                case NotchMediaHitZone::LyricsOffsetReset:
                    media_.lyrics_offset_sec = 0.0;
                    if (!media_.title.empty()) emit_action("set_lyrics_offset", media_.title, media_.artist, 0.0);
                    render_frame();
                    return 0;
                case NotchMediaHitZone::LyricsOffsetPlus:
                    media_.lyrics_offset_sec = std::clamp(std::round((media_.lyrics_offset_sec + 0.2) * 10.0) / 10.0, -5.0, 5.0);
                    if (!media_.title.empty()) emit_action("set_lyrics_offset", media_.title, media_.artist, media_.lyrics_offset_sec);
                    render_frame();
                    return 0;
                case NotchMediaHitZone::LyricsProviderBtn:
                    media_.provider_dropdown_open = !media_.provider_dropdown_open;
                    render_frame();
                    return 0;
                case NotchMediaHitZone::LyricsProviderBackdrop:
                    media_.provider_dropdown_open = false;
                    render_frame();
                    return 0;
                case NotchMediaHitZone::LyricsProviderItem:
                case NotchMediaHitZone::LyricsFallbackChip: {
                    const auto& providers = notch_lyrics_providers_meta();
                    if (hit.provider_item_index >= 0 && hit.provider_item_index < static_cast<int>(providers.size())) {
                        std::string next_id = providers[static_cast<size_t>(hit.provider_item_index)].id;
                        media_.selected_lyrics_provider = next_id;
                        media_.provider_dropdown_open = false;
                        if (live_media_enabled_ && media_.has_media) {
                            media_.lyrics.clear();
                            media_.lyrics_loading = true;
                            media_.lyrics_instrumental = false;
                            media_.active_lyrics_provider_id.clear();
                            lyrics_fetcher_.request_lyrics(media_.title, media_.artist, media_.duration_sec, next_id, false);
                        } else if (lyrics_request_cb_ && media_.has_media) {
                            media_.lyrics.clear();
                            media_.lyrics_loading = true;
                            lyrics_request_cb_(next_id, false);
                        }
                    }
                    render_frame();
                    return 0;
                }
                case NotchMediaHitZone::LyricsRefreshBtn:
                    media_.provider_dropdown_open = false;
                    media_inter_.plain_lyrics_scroll_y = 0.0f;
                    if (live_media_enabled_ && media_.has_media) {
                        media_.lyrics.clear();
                        media_.lyrics_loading = true;
                        media_.lyrics_instrumental = false;
                        media_.active_lyrics_provider_id.clear();
                        lyrics_fetcher_.request_lyrics(media_.title, media_.artist, media_.duration_sec, media_.selected_lyrics_provider, true);
                    } else if (lyrics_request_cb_ && media_.has_media) {
                        media_.lyrics.clear();
                        media_.lyrics_loading = true;
                        lyrics_request_cb_(media_.selected_lyrics_provider, true);
                    }
                    render_frame();
                    return 0;
                case NotchMediaHitZone::LyricsShareBtn: {
                    if (!demo_mode_ && action_cb_) {
                        JsonObject pl;
                        pl["title"] = media_.title;
                        pl["artist"] = media_.artist;
                        pl["album"] = media_.album;
                        pl["thumbnail"] = media_.album_art_path;
                        pl["synced"] = media_.lyrics_synced;
                        int active_idx = (media_.lyrics_synced && !media_.lyrics.empty())
                            ? std::max(0, find_active_lyric_line_index(media_.lyrics, media_.position_sec + media_.lyrics_offset_sec + 0.2))
                            : 0;
                        pl["activeIndex"] = active_idx;
                        JsonArray lines;
                        for (const auto& l : media_.lyrics) {
                            JsonObject lo;
                            lo["time"] = l.time_sec;
                            lo["text"] = l.text;
                            lines.push_back(JsonValue(std::move(lo)));
                        }
                        pl["lines"] = JsonValue(std::move(lines));
                        emit_action("open_lyrics_share", "", "", 0.0, false, 0, JsonValue(std::move(pl)));
                        render_frame();
                        return 0;
                    }
                    std::string quote;
                    if (!media_.lyrics.empty()) {
                        int idx = media_.lyrics_synced
                            ? std::max(0, find_active_lyric_line_index(media_.lyrics, media_.position_sec + media_.lyrics_offset_sec + 0.2))
                            : 0;
                        if (idx >= 0 && idx < static_cast<int>(media_.lyrics.size())) {
                            quote = "\"" + media_.lyrics[static_cast<size_t>(idx)].text + "\"";
                        }
                    }
                    std::string share_txt = quote.empty()
                        ? (media_.title + (media_.artist.empty() ? "" : (" — " + media_.artist)))
                        : (quote + "\n— " + media_.title + (media_.artist.empty() ? "" : (" (" + media_.artist + ")")));
                    if (!share_txt.empty() && OpenClipboard(hwnd_)) {
                        EmptyClipboard();
                        int wn = MultiByteToWideChar(CP_UTF8, 0, share_txt.c_str(), static_cast<int>(share_txt.size()), nullptr, 0);
                        if (wn > 0) {
                            HGLOBAL hmem = GlobalAlloc(GMEM_MOVEABLE, static_cast<size_t>(wn + 1) * sizeof(wchar_t));
                            if (hmem) {
                                wchar_t* ptr = static_cast<wchar_t*>(GlobalLock(hmem));
                                if (ptr) {
                                    MultiByteToWideChar(CP_UTF8, 0, share_txt.c_str(), static_cast<int>(share_txt.size()), ptr, wn);
                                    ptr[wn] = L'\0';
                                    GlobalUnlock(hmem);
                                    SetClipboardData(CF_UNICODETEXT, hmem);
                                } else {
                                    GlobalFree(hmem);
                                }
                            }
                        }
                        CloseClipboard();
                        last_clipboard_seq_ = GetClipboardSequenceNumber();
                    }
                    render_frame();
                    return 0;
                }
                case NotchMediaHitZone::QueueOpenAppBtn: {
                    std::string src_l = media_.app_source;
                    for (char& c : src_l) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
                    const wchar_t* target = L"mswindowsmusic:";
                    if (src_l.find("spotify") != std::string::npos) target = L"spotify:";
                    else if (src_l.find("youtube music") != std::string::npos) target = L"https://music.youtube.com";
                    else if (src_l.find("youtube") != std::string::npos) target = L"https://www.youtube.com";
                    else if (src_l.find("apple") != std::string::npos || src_l.find("itunes") != std::string::npos) target = L"music://";
                    else if (src_l.find("tidal") != std::string::npos) target = L"https://listen.tidal.com";
                    else if (src_l.find("deezer") != std::string::npos) target = L"https://www.deezer.com";
                    else if (src_l.find("soundcloud") != std::string::npos) target = L"https://soundcloud.com";
                    else if (src_l.find("amazon") != std::string::npos) target = L"https://music.amazon.com";
                    else if (src_l.find("qobuz") != std::string::npos) target = L"https://play.qobuz.com";
                    else if (src_l.find("bandcamp") != std::string::npos) target = L"https://bandcamp.com";
                    ShellExecuteW(nullptr, L"open", target, nullptr, nullptr, SW_SHOWNORMAL);
                    return 0;
                }
                case NotchMediaHitZone::QueueHistoryItem:
                    start_queue_replay(hit.queue_item_index);
                    return 0;
                case NotchMediaHitZone::QueueHistoryOpenBtn: {
                    auto hist = collect_display_queue_history(media_);
                    if (hit.queue_item_index >= 0 && hit.queue_item_index < static_cast<int>(hist.size())) {
                        const auto* it = hist[static_cast<size_t>(hit.queue_item_index)];
                        std::string q = it->title + (it->artist.empty() ? "" : (" " + it->artist));
                        std::string enc;
                        for (unsigned char c : q) {
                            if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_') {
                                enc.push_back(static_cast<char>(c));
                            } else if (c == ' ') {
                                enc += "%20";
                            }
                        }
                        std::string src_l = media_.app_source;
                        for (char& c : src_l) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
                        std::string url = (src_l.find("spotify") != std::string::npos)
                            ? ("spotify:search:" + enc)
                            : (src_l.find("youtube") != std::string::npos)
                                ? ("https://music.youtube.com/search?q=" + enc)
                                : ("https://music.apple.com/search?term=" + enc);
                        int wn = MultiByteToWideChar(CP_UTF8, 0, url.c_str(), static_cast<int>(url.size()), nullptr, 0);
                        if (wn > 0) {
                            std::wstring url_w(static_cast<size_t>(wn), L'\0');
                            MultiByteToWideChar(CP_UTF8, 0, url.c_str(), static_cast<int>(url.size()), url_w.data(), wn);
                            ShellExecuteW(nullptr, L"open", url_w.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
                        }
                    }
                    return 0;
                }
                case NotchMediaHitZone::LyricLine:
                    if (hit.lyric_line_index >= 0 && hit.lyric_line_index < static_cast<int>(media_.lyrics.size())) {
                        media_.position_sec = media_.lyrics[static_cast<size_t>(hit.lyric_line_index)].time_sec;
                        if (live_media_enabled_ || media_control_cb_) {
                            dispatch_smtc_control(SmtcControlKind::Seek, media_.position_sec);
                        }
                        render_frame();
                    }
                    return 0;
                default:
                    return 0;
            }
        }

        case WM_DROPFILES: {
            HDROP hdrop = reinterpret_cast<HDROP>(wp);
            UINT count = DragQueryFileW(hdrop, 0xFFFFFFFF, nullptr, 0);
            std::vector<std::string> dropped_paths;
            dropped_paths.reserve(count);
            for (UINT i = 0; i < count; ++i) {
                UINT len_needed = DragQueryFileW(hdrop, i, nullptr, 0);
                if (len_needed == 0) continue;
                std::vector<wchar_t> path_w(static_cast<size_t>(len_needed) + 1, L'\0');
                if (DragQueryFileW(hdrop, i, path_w.data(), len_needed + 1) > 0) {
                    int wlen = static_cast<int>(len_needed);
                    int n = WideCharToMultiByte(CP_UTF8, 0, path_w.data(), wlen, nullptr, 0, nullptr, nullptr);
                    if (n > 0) {
                        std::string path_u8(static_cast<size_t>(n), '\0');
                        int written = WideCharToMultiByte(CP_UTF8, 0, path_w.data(), wlen, path_u8.data(), n, nullptr, nullptr);
                        if (written > 0) {
                            path_u8.resize(static_cast<size_t>(written));
                            dropped_paths.push_back(std::move(path_u8));
                        }
                    }
                }
            }
            DragFinish(hdrop);
            on_file_drop(std::move(dropped_paths));
            return 0;
        }

        case WM_MOUSEHWHEEL: {
            if (!expanded_) break;
            POINT pt{ static_cast<short>(LOWORD(lp)), static_cast<short>(HIWORD(lp)) };
            ScreenToClient(hwnd_, &pt);
            float x_dip = static_cast<float>(pt.x) / dpr_;
            float y_dip = static_cast<float>(pt.y) / dpr_;
            map_expanded_hit_point(x_dip, y_dip);
            short raw_h = GET_WHEEL_DELTA_WPARAM(wp);
            float hdelta = static_cast<float>(raw_h) * 0.6f;

            // 0. Bottom Navbar horizontal scroll (mouse tilt wheel / 2-finger touchpad swipe) -> switch tabs immediately
            auto hfhit = hit_test_notch_panel_frame(unscaled_expanded_body_rect(last_body_rect_), frame_state_, x_dip, y_dip);
            bool on_bottom_nav_h = !frame_state_.hide_page_dots &&
                (hfhit.zone == PanelFrameHitZone::BottomNavbar || hfhit.zone == PanelFrameHitZone::BottomNavTab);
            if (!on_bottom_nav_h) {
                // 1. Horizontal scroll rows consume WM_MOUSEHWHEEL directly (1:1 MiniNotePanel & DropShelfPanel)
                if (!frame_state_.settings_active && !frame_state_.notif_active && frame_state_.current_tab_idx == 7 && notes_.editing_note_id < 0 &&
                    notes_is_point_in_cards_row(media_content_rect(), x_dip, y_dip)) {
                    float max_s = notes_compute_max_scroll_x(media_content_rect(), notes_);
                    notes_.scroll_target_x = std::clamp(notes_.scroll_target_x + hdelta, 0.0f, max_s);
                    start_anim_timer();
                    return 0;
                }
                if (!frame_state_.settings_active && !frame_state_.notif_active && frame_state_.current_tab_idx == 9 && water_.sub_view == NotchWaterSubView::Streak) {
                    water_.streak_scroll_target_x = std::clamp(water_.streak_scroll_target_x + hdelta, 0.0f, 460.0f);
                    render_frame();
                    return 0;
                }
                if (!frame_state_.settings_active && !frame_state_.notif_active && frame_state_.current_tab_idx == 4 && !shelf_.show_settings &&
                    shelf_.transfer_mode == NotchShelfTransferMode::Idle && shelf_is_point_in_file_row(media_content_rect(), x_dip, y_dip)) {
                    float max_s = shelf_compute_max_scroll_x(media_content_rect(), shelf_);
                    shelf_.scroll_target_x = std::clamp(shelf_.scroll_target_x + hdelta, 0.0f, max_s);
                    start_anim_timer();
                    return 0;
                }
            }

            // 2. Bottom Navbar / Global 2-finger touchpad horizontal tab swipe (1:1 PanelNavHeader.tsx:751-842)
            if ((!on_bottom_nav_h && is_tab_swipe_disabled()) || (GetKeyState(VK_SHIFT) & 0x8000)) return 0;
            uint64_t now = GetTickCount64();
            int dir = (raw_h > 0) ? 1 : ((raw_h < 0) ? -1 : 0);
            if (dir == 0) return 0;
            if (now - last_hwheel_ms_ > 150 || (hwheel_locked_dir_ != 0 && dir != hwheel_locked_dir_)) {
                hwheel_locked_dir_ = 0;
                hwheel_accum_ = 0.0f;
            }
            last_hwheel_ms_ = now;
            if (hwheel_locked_dir_ != 0) return 0;
            hwheel_accum_ += static_cast<float>(raw_h);
            if (std::abs(hwheel_accum_) >= 48.0f) {
                bool is_next = (hwheel_accum_ > 0.0f);
                hwheel_accum_ = 0.0f;
                hwheel_locked_dir_ = is_next ? 1 : -1;
                last_swipe_ms_ = now;
                if (is_next && frame_state_.has_next) set_active_tab(neighbor_tab(1));
                else if (!is_next && frame_state_.has_prev) set_active_tab(neighbor_tab(-1));
            }
            return 0;
        }

        case WM_MOUSEWHEEL: {
            POINT pt{ static_cast<short>(LOWORD(lp)), static_cast<short>(HIWORD(lp)) };
            ScreenToClient(hwnd_, &pt);
            float x_dip = static_cast<float>(pt.x) / dpr_;
            float y_dip = static_cast<float>(pt.y) / dpr_;
            short wheel_delta = GET_WHEEL_DELTA_WPARAM(wp);
            float wheel_notches = -static_cast<float>(wheel_delta) / static_cast<float>(WHEEL_DELTA);
            bool shift_down = (GetKeyState(VK_SHIFT) & 0x8000) != 0;

            // Collapsed (Idle) Notch vertical wheel -> Master Volume HUD (1% per notch)
            if (!expanded_) {
                int step = (wheel_delta > 0) ? 1 : -1;
                int next_v = std::clamp(media_.volume_pct + step, 0, 100);
                media_.volume_pct = next_v; control_.volume_pct = next_v; mixer_.master_volume_pct = next_v;
                emit_action("set_master_volume", "", "", static_cast<double>(next_v) / 100.0);
                trigger_hud(NotchHudKind::Volume, next_v, next_v == 0, "Volume", 1800);
                return 0;
            }

            // Bottom Navbar or Title Bar vertical mouse wheel / touchpad scroll -> Prev/Next Tab switch
            map_expanded_hit_point(x_dip, y_dip);
            auto fhit = hit_test_notch_panel_frame(unscaled_expanded_body_rect(last_body_rect_), frame_state_, x_dip, y_dip);
            bool on_bottom_nav = !frame_state_.hide_page_dots &&
                (fhit.zone == PanelFrameHitZone::BottomNavbar || fhit.zone == PanelFrameHitZone::BottomNavTab);
            bool on_title_bar = (!shift_down && !is_tab_swipe_disabled() && fhit.zone == PanelFrameHitZone::TitleBar);
            if (on_bottom_nav || on_title_bar) {
                uint64_t now = GetTickCount64();
                // Accumulate high-res Precision Touchpad deltas smoothly; physical wheel clicks (±120) trigger immediately
                if (now - last_nav_wheel_ms_ > 160 || (nav_wheel_accum_ * static_cast<float>(wheel_delta) < 0.0f)) {
                    nav_wheel_accum_ = 0.0f;
                }
                last_nav_wheel_ms_ = now;
                nav_wheel_accum_ += static_cast<float>(wheel_delta);
                constexpr float kNavWheelThreshold = 60.0f;
                UINT cooldown_ms = (std::abs(wheel_delta) >= WHEEL_DELTA) ? 90u : 180u;
                if (std::abs(nav_wheel_accum_) >= kNavWheelThreshold && (now - last_swipe_ms_ >= cooldown_ms)) {
                    bool is_next = (nav_wheel_accum_ < 0.0f);
                    nav_wheel_accum_ = 0.0f;
                    last_swipe_ms_ = now;
                    if (is_next && frame_state_.has_next) set_active_tab(neighbor_tab(1));
                    else if (!is_next && frame_state_.has_prev) set_active_tab(neighbor_tab(-1));
                }
                return 0;
            }

            if (frame_state_.settings_active) {
                float delta = wheel_notches * 32.0f;
                float max_s = settings_compute_max_scroll_y(media_content_rect(), cfg_, settings_);
                settings_.scroll_target_y = std::clamp(settings_.scroll_target_y + delta, 0.0f, max_s);
                start_anim_timer();
                return 0;
            }
            if (frame_state_.notif_active) {
                float delta = wheel_notches * 28.0f;
                notifs_.list_scroll_y = std::clamp(notifs_.list_scroll_y + delta, 0.0f, 220.0f);
                render_frame();
                return 0;
            }
            if (frame_state_.current_tab_idx == kNotchAiChatTabId) {
                float delta = wheel_notches * 36.0f;
                if (ai_chat_.history_open) {
                    float max_hs = ai_chat_compute_history_max_scroll_y(media_content_rect(), ai_chat_);
                    ai_chat_.history_scroll_y = std::clamp(ai_chat_.history_scroll_y + delta, 0.0f, max_hs);
                    render_frame();
                    return 0;
                }
                float max_s = ai_chat_compute_max_scroll_y(
                    shared_ ? shared_->dwrite_factory() : nullptr,
                    media_content_rect(), ai_chat_
                );
                ai_chat_.scroll_target_y = std::clamp(ai_chat_.scroll_target_y + delta, 0.0f, max_s);
                ai_chat_.auto_follow_bottom = (ai_chat_.scroll_target_y >= max_s - 6.0f);
                start_anim_timer();
                return 0;
            }
            if (frame_state_.current_tab_idx == 10) {
                auto prhit = hit_test_notch_prayer_panel(media_content_rect(), prayer_, x_dip, y_dip, frame_state_.show_settings_button);
                if (!shift_down && prayer_.sub_view == NotchPrayerSubView::Main && prhit.zone == NotchPrayerHitZone::HeaderTitleArea) {
                    uint64_t now = GetTickCount64();
                    if (now - last_swipe_ms_ >= 180) {
                        last_swipe_ms_ = now;
                        if (wheel_delta < 0 && frame_state_.has_next) set_active_tab(neighbor_tab(1));
                        else if (wheel_delta > 0 && frame_state_.has_prev) set_active_tab(neighbor_tab(-1));
                    }
                    return 0;
                }
                if (prayer_.sub_view == NotchPrayerSubView::Reminders && prhit.zone == NotchPrayerHitZone::RemVolumeSlider) {
                    int step = (wheel_delta > 0) ? 5 : -5;
                    prayer_.settings.adzan_volume = std::clamp(prayer_.settings.adzan_volume + step, 0, 100);
                    sync_store_section_to_host("prayer");
                    render_frame();
                    return 0;
                }
                if (prayer_.sub_view == NotchPrayerSubView::Location && prayer_.city_query.size() >= 2) {
                    float delta = wheel_notches * 28.0f;
                    auto idxs = prayer_filtered_city_indices(prayer_.city_query);
                    float max_s = std::max(0.0f, static_cast<float>(idxs.size()) * 38.0f - 110.0f);
                    prayer_.search_scroll_y = std::clamp(prayer_.search_scroll_y + delta, 0.0f, max_s);
                    render_frame();
                    return 0;
                }
                return 0;
            }
            if (frame_state_.current_tab_idx == 9) {
                if (water_.sub_view == NotchWaterSubView::Streak) {
                    float delta = wheel_notches * 72.0f;
                    water_.streak_scroll_target_x = std::clamp(water_.streak_scroll_target_x + delta, 0.0f, 460.0f);
                    render_frame();
                    return 0;
                }
                if (water_.sub_view == NotchWaterSubView::History && water_.history_show_logs) {
                    float delta = wheel_notches * 28.0f;
                    float max_s = std::max(0.0f, static_cast<float>(water_.today_records.size()) * 26.0f - 84.0f);
                    water_.history_logs_scroll_y = std::clamp(water_.history_logs_scroll_y + delta, 0.0f, max_s);
                    render_frame();
                    return 0;
                }
                if (water_.sub_view == NotchWaterSubView::Capsule) {
                    water_adjust_cup(water_, (wheel_delta > 0) ? 50 : -50);
                    sync_store_section_to_host("water");
                    render_frame();
                    return 0;
                }
                return 0;
            }
            if (frame_state_.current_tab_idx == 8) {
                float delta = wheel_notches * 36.0f;
                float max_s = clip_compute_max_scroll_y(media_content_rect(), clip_);
                clip_.scroll_target_y = std::clamp(clip_.scroll_target_y + delta, 0.0f, max_s);
                start_anim_timer();
                return 0;
            }
            if (frame_state_.current_tab_idx == 7 && notes_.editing_note_id < 0) {
                float delta = wheel_notches * 72.0f;
                float max_s = notes_compute_max_scroll_x(media_content_rect(), notes_);
                notes_.scroll_target_x = std::clamp(notes_.scroll_target_x + delta, 0.0f, max_s);
                start_anim_timer();
                return 0;
            }
            if (frame_state_.current_tab_idx == 6 && !mixer_.show_output_view) {
                auto mhit = hit_test_notch_volume_mixer_panel(media_content_rect(), mixer_, x_dip, y_dip);
                if (mhit.zone == NotchMixerHitZone::MasterCapsule) {
                    int step = (wheel_delta > 0) ? 1 : -1;
                    int next_v = std::clamp(mixer_.master_volume_pct + step, 0, 100);
                    mixer_.master_volume_pct = next_v; media_.volume_pct = next_v; control_.volume_pct = next_v;
                    emit_action("set_master_volume", "", "", static_cast<double>(next_v) / 100.0);
                    render_frame();
                    return 0;
                }
                float delta = wheel_notches * 28.0f;
                float max_scroll = std::max(0.0f, static_cast<float>(mixer_.sessions.size()) * 42.0f - 96.0f);
                mixer_.apps_scroll_y = std::clamp(mixer_.apps_scroll_y + delta, 0.0f, max_scroll);
                render_frame();
                return 0;
            }
            if (frame_state_.current_tab_idx == 4 && !shelf_.show_settings && shelf_.transfer_mode == NotchShelfTransferMode::Idle) {
                float delta = wheel_notches * 72.0f;
                float max_s = shelf_compute_max_scroll_x(media_content_rect(), shelf_);
                shelf_.scroll_target_x = std::clamp(shelf_.scroll_target_x + delta, 0.0f, max_s);
                start_anim_timer();
                return 0;
            }
            if (frame_state_.current_tab_idx == 2) {
                float delta = wheel_notches * 28.0f;
                todo_.scroll_y = std::clamp(todo_.scroll_y + delta, 0.0f, 160.0f);
                render_frame();
                return 0;
            }
            if (frame_state_.current_tab_idx == 1 && control_.active_submenu == NotchControlSubmenu::None) {
                int delta = (wheel_delta > 0) ? 2 : -2;
                if (shift_down) {
                    control_.brightness_pct = std::clamp(control_.brightness_pct + delta, 0, 100);
                    emit_action("set_brightness", "", "", static_cast<double>(control_.brightness_pct));
                    render_frame();
                    return 0;
                }
                auto chit = hit_test_notch_control_center_panel(media_content_rect(), control_, x_dip, y_dip);
                if (chit.zone == NotchControlHitZone::BrightnessSlider) {
                    control_.brightness_pct = std::clamp(control_.brightness_pct + delta, 0, 100);
                    emit_action("set_brightness", "", "", static_cast<double>(control_.brightness_pct));
                    render_frame();
                    return 0;
                }
                if (chit.zone == NotchControlHitZone::VolumeSlider) {
                    int vdelta = (wheel_delta > 0) ? 1 : -1;
                    control_.volume_pct = std::clamp(control_.volume_pct + vdelta, 0, 100);
                    media_.volume_pct = control_.volume_pct;
                    mixer_.master_volume_pct = control_.volume_pct;
                    emit_action("set_master_volume", "", "", static_cast<double>(control_.volume_pct) / 100.0);
                    render_frame();
                    return 0;
                }
            }
            if (frame_state_.current_tab_idx == 0) {
                D2D1_RECT_F mc = media_content_rect();
                auto mhit = hit_test_notch_media_panel(
                    mc, media_, media_inter_, x_dip, y_dip,
                    shared_ ? shared_->dwrite_factory() : nullptr
                );
                if (mhit.zone == NotchMediaHitZone::VolumeBar) {
                    int step = (wheel_delta > 0) ? 1 : -1;
                    int next_v = std::clamp(media_.volume_pct + step, 0, 100);
                    media_.volume_pct = next_v; control_.volume_pct = next_v; mixer_.master_volume_pct = next_v;
                    emit_action("set_master_volume", "", "", static_cast<double>(next_v) / 100.0);
                    render_frame();
                    return 0;
                }
                if (x_dip > (mc.left + mc.right) * 0.5f) {
                    float delta = wheel_notches * 32.0f;
                    if (media_.show_lyrics) {
                        if (media_.lyrics_synced) {
                            media_inter_.lyrics_scroll_y.target = std::max(0.0f, media_inter_.lyrics_scroll_y.target + delta);
                            media_inter_.user_scroll_until_ms = GetTickCount64() + 4500;
                        } else {
                            float max_s = std::max(0.0f, static_cast<float>(media_.lyrics.size()) * 22.0f - 110.0f);
                            media_inter_.plain_lyrics_scroll_y = std::clamp(media_inter_.plain_lyrics_scroll_y + delta, 0.0f, max_s);
                        }
                    } else {
                        auto hist = collect_display_queue_history(media_);
                        float avail_h = std::max(60.0f, (mc.bottom - mc.top) - 96.0f);
                        float max_s = std::max(0.0f, static_cast<float>(hist.size()) * 42.0f - avail_h);
                        media_inter_.queue_scroll_y = std::clamp(media_inter_.queue_scroll_y + delta, 0.0f, max_s);
                    }
                    render_frame();
                    return 0;
                }
            }
            break;
        }

        case WM_CLIPBOARDUPDATE: {
            if (!settings_.clipboard_enabled) {
                return 0;
            }
            DWORD seq = GetClipboardSequenceNumber();
            if (clip_.ignore_next_clip_event) {
                clip_.ignore_next_clip_event = false;
                if (seq != 0) last_clipboard_seq_ = seq;
                return 0;
            }
            if (seq != 0 && seq == last_clipboard_seq_) {
                return 0;
            }
            // Skip delayed-render clipboard queries when the owning window is hung (avoids WM_RENDERFORMAT freeze)
            HWND clip_owner = GetClipboardOwner();
            if (clip_owner && IsHungAppWindow(clip_owner)) {
                if (seq != 0) last_clipboard_seq_ = seq;
                return 0;
            }
            std::string copied_u8;
            if (OpenClipboard(hwnd_)) {
                HANDLE hdata = GetClipboardData(CF_UNICODETEXT);
                if (hdata) {
                    const wchar_t* wstr = static_cast<const wchar_t*>(GlobalLock(hdata));
                    if (wstr) {
                        // Cap read to 64K UTF-16 code units so huge clipboard blobs never stall the UI thread
                        constexpr size_t kMaxClipWchars = 65536;
                        int wlen = static_cast<int>(wcsnlen(wstr, kMaxClipWchars));
                        if (wlen > 0) {
                            int n = WideCharToMultiByte(CP_UTF8, 0, wstr, wlen, nullptr, 0, nullptr, nullptr);
                            if (n > 0) {
                                copied_u8.assign(static_cast<size_t>(n), '\0');
                                int written = WideCharToMultiByte(CP_UTF8, 0, wstr, wlen, copied_u8.data(), n, nullptr, nullptr);
                                if (written > 0) {
                                    copied_u8.resize(static_cast<size_t>(written));
                                    clip_add_text_from_os(clip_, copied_u8);
                                } else {
                                    copied_u8.clear();
                                }
                            }
                        }
                        GlobalUnlock(hdata);
                    }
                }
                CloseClipboard();
                if (seq != 0) last_clipboard_seq_ = seq;
                if (!copied_u8.empty()) {
                    sync_store_section_to_host("clipboard");
                } else if (settings_.ocr_enabled && (IsClipboardFormatAvailable(CF_DIB) || IsClipboardFormatAvailable(CF_BITMAP))) {
                    emit_action("ocr_clipboard_image");
                    return 0;
                }
                if (expanded_ && frame_state_.current_tab_idx == 8) {
                    render_frame();
                } else if (!expanded_ && !copied_u8.empty()) {
                    std::string preview = copied_u8;
                    for (char& ch : preview) if (ch == '\r' || ch == '\n' || ch == '\t') ch = ' ';
                    size_t cp_count = 0;
                    size_t cut_pos = 0;
                    while (cut_pos < preview.size() && cp_count < 28) {
                        unsigned char b = static_cast<unsigned char>(preview[cut_pos]);
                        size_t char_len = (b < 0x80) ? 1 : ((b & 0xE0) == 0xC0 ? 2 : ((b & 0xF0) == 0xE0 ? 3 : 4));
                        if (cut_pos + char_len > preview.size()) break;
                        cut_pos += char_len;
                        ++cp_count;
                    }
                    if (cut_pos < preview.size()) {
                        preview = preview.substr(0, cut_pos) + "...";
                    }
                    show_idle_notif(NotchIdleNotifKind::Clipboard, "", tr("Disalin", "Copied"), preview, true, 2600, false);
                }
            }
            return 0;
        }

        case WM_CHAR:
            if (!expanded_ && is_quick_capture_active() && !quick_capture_.saved) {
                wchar_t ch = static_cast<wchar_t>(wp);
                if (ch == 0x16) {
                    // Ctrl+V paste from clipboard
                    if (OpenClipboard(hwnd_)) {
                        HANDLE hdata = GetClipboardData(CF_UNICODETEXT);
                        if (hdata) {
                            const wchar_t* wstr = static_cast<const wchar_t*>(GlobalLock(hdata));
                            if (wstr) {
                                int wlen = static_cast<int>(std::wcslen(wstr));
                                int n = (wlen > 0) ? WideCharToMultiByte(CP_UTF8, 0, wstr, wlen, nullptr, 0, nullptr, nullptr) : 0;
                                if (n > 0) {
                                    std::string clip_u8(static_cast<size_t>(n), '\0');
                                    int written = WideCharToMultiByte(CP_UTF8, 0, wstr, wlen, clip_u8.data(), n, nullptr, nullptr);
                                    if (written > 0) {
                                        clip_u8.resize(static_cast<size_t>(written));
                                        if (quick_capture_.kind == NotchQuickCaptureKind::QuickTodo) {
                                            for (char& c : clip_u8) if (c == '\r' || c == '\n') c = ' ';
                                        } else {
                                            clip_u8.erase(std::remove(clip_u8.begin(), clip_u8.end(), '\r'), clip_u8.end());
                                        }
                                        size_t cap = (quick_capture_.kind == NotchQuickCaptureKind::QuickNote) ? 1000 : 180;
                                        size_t rem = cap - std::min(cap, quick_capture_.input_text.size());
                                        notch_utf8_truncate_bytes(clip_u8, rem);
                                        quick_capture_.input_text += clip_u8;
                                        if (quick_capture_.kind == NotchQuickCaptureKind::QuickTodo) {
                                            bool had_due = quick_capture_.has_effective_due();
                                            quick_capture_.nlp = parse_quick_todo_nlp(quick_capture_.input_text, is_id_ui());
                                            if (quick_capture_.has_effective_due() != had_due) {
                                                set_hit_region_for_state(false);
                                                update_spring_targets(false);
                                                start_anim_timer();
                                            }
                                        }
                                    }
                                }
                                GlobalUnlock(hdata);
                            }
                        }
                        CloseClipboard();
                    }
                    quick_capture_.caret_visible = true;
                    render_frame();
                    return 0;
                }
                if (ch == L'\b' || ch == 0x7F) {
                    if (ch == 0x7F) notch_pop_utf8_word(quick_capture_.input_text);
                    else notch_pop_utf8_codepoint(quick_capture_.input_text);
                    if (quick_capture_.kind == NotchQuickCaptureKind::QuickTodo) {
                        bool had_due = quick_capture_.has_effective_due();
                        quick_capture_.nlp = parse_quick_todo_nlp(quick_capture_.input_text, is_id_ui());
                        if (quick_capture_.has_effective_due() != had_due) {
                            set_hit_region_for_state(false);
                            update_spring_targets(false);
                            start_anim_timer();
                        }
                    }
                    quick_capture_.caret_visible = true;
                    render_frame();
                    return 0;
                }
                if (ch == L'\r' || ch == L'\n') {
                    bool shift_down = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
                    if (quick_capture_.kind == NotchQuickCaptureKind::QuickNote && shift_down) {
                        if (quick_capture_.input_text.size() < 1000) {
                            quick_capture_.input_text.push_back('\n');
                            quick_capture_.caret_visible = true;
                            render_frame();
                        }
                        return 0;
                    }
                    if (quick_capture_.input_text.find_first_not_of(" \t\r\n") == std::string::npos) {
                        if (quick_capture_.kind == NotchQuickCaptureKind::QuickNote) {
                            close_quick_capture();
                        }
                        return 0;
                    }
                    commit_quick_capture();
                    return 0;
                }
                size_t cap = (quick_capture_.kind == NotchQuickCaptureKind::QuickNote) ? 1000 : 180;
                if (ch >= 0x20 && ch != 0x7F && quick_capture_.input_text.size() < cap) {
                    quick_capture_.input_text += notch_utf16_char_to_utf8(ch);
                    if (quick_capture_.kind == NotchQuickCaptureKind::QuickTodo) {
                        bool had_due = quick_capture_.has_effective_due();
                        quick_capture_.nlp = parse_quick_todo_nlp(quick_capture_.input_text, is_id_ui());
                        if (quick_capture_.has_effective_due() != had_due) {
                            set_hit_region_for_state(false);
                            update_spring_targets(false);
                            start_anim_timer();
                        }
                    }
                    quick_capture_.caret_visible = true;
                    render_frame();
                    return 0;
                }
                return 0;
            }
            if (expanded_ && frame_state_.settings_active) {
                wchar_t ch = static_cast<wchar_t>(wp);
                if (settings_.weather_search_focused) {
                    if (ch == L'\b') {
                        notch_pop_utf8_codepoint(settings_.weather_search_query);
                        render_frame(); return 0;
                    }
                    if (ch >= 0x20 && ch != 0x7F && settings_.weather_search_query.size() < 48) {
                        settings_.weather_search_query += notch_utf16_char_to_utf8(ch);
                        render_frame(); return 0;
                    }
                }
                if (settings_.surface_picker.hex_focused || settings_.text_picker.hex_focused) {
                    bool is_txt = settings_.text_picker.hex_focused;
                    auto& pk = is_txt ? settings_.text_picker : settings_.surface_picker;
                    auto& hex_ref = is_txt ? cfg_.custom_text_color : cfg_.custom_color;
                    if (ch == L'\b') {
                        if (!pk.hex_draft.empty()) pk.hex_draft.pop_back();
                        render_frame(); return 0;
                    }
                    if (ch == L'\r') {
                        hex_ref = normalize_hex_str(pk.hex_draft, is_txt ? "#ffffff" : "#0f172a");
                        pk.hex_draft = hex_ref.substr(1);
                        pk.hex_focused = false;
                        release_notch_text_input_if_unfocused();
                        apply_config(cfg_); sync_config_to_host(); return 0;
                    }
                    if (ch < 127 && std::isxdigit(static_cast<unsigned char>(ch)) && pk.hex_draft.size() < 6) {
                        pk.hex_draft.push_back(static_cast<char>(ch));
                        if (pk.hex_draft.size() == 6) {
                            hex_ref = "#" + pk.hex_draft;
                            apply_config(cfg_);
                            sync_config_to_host();
                        } else {
                            render_frame();
                        }
                        return 0;
                    }
                }
            }
            if (expanded_ && frame_state_.current_tab_idx == kNotchAiChatTabId && !frame_state_.notif_active && !frame_state_.settings_active && ai_chat_.input_focused) {
                wchar_t ch = static_cast<wchar_t>(wp);
                if (ch == 0x01 || ch == 0x03) {
                    return 0; // Ctrl+A / Ctrl+C handled in WM_KEYDOWN
                }
                if (ch == 0x16) {
                    std::string pasted = read_os_clipboard_utf8();
                    for (char& c : pasted) if (c == '\r' || c == '\n') c = ' ';
                    ai_input_insert_utf8(ai_chat_, std::move(pasted));
                    ai_chat_.caret_anchor_ms = GetTickCount64();
                    render_frame(); return 0;
                }
                if (ch == 0x7F) {
                    ai_input_backspace_word(ai_chat_);
                    ai_chat_.caret_anchor_ms = GetTickCount64();
                    render_frame(); return 0;
                }
                if (ch == L'\r') {
                    if (!ai_chat_.is_streaming) {
                        send_ai_chat_prompt();
                    }
                    return 0;
                }
                if (ch == L'\b') {
                    ai_input_backspace(ai_chat_);
                    ai_chat_.caret_anchor_ms = GetTickCount64();
                    render_frame(); return 0;
                }
                if (ch >= 0x20 && ch != 0x7F) {
                    ai_input_insert_utf8(ai_chat_, notch_utf16_char_to_utf8(ch));
                    ai_chat_.caret_anchor_ms = GetTickCount64();
                    render_frame(); return 0;
                }
            }
            if (expanded_ && frame_state_.current_tab_idx == 10 && !frame_state_.notif_active && !frame_state_.settings_active &&
                prayer_.sub_view == NotchPrayerSubView::Location && prayer_.search_focused) {
                wchar_t ch = static_cast<wchar_t>(wp);
                if (ch == 0x16) {
                    std::string pasted = read_os_clipboard_utf8();
                    for (char c : pasted) {
                        if (c == '\r' || c == '\n') break;
                        if (prayer_.city_query.size() < 48) prayer_.city_query.push_back(c);
                    }
                    prayer_.search_scroll_y = 0.0f;
                    render_frame(); return 0;
                }
                if (ch == 0x7F) {
                    notch_pop_utf8_word(prayer_.city_query);
                    prayer_.search_scroll_y = 0.0f;
                    render_frame(); return 0;
                }
                if (ch == L'\r') {
                    std::string q = prayer_.city_query;
                    while (!q.empty() && std::isspace(static_cast<unsigned char>(q.front()))) q.erase(q.begin());
                    while (!q.empty() && std::isspace(static_cast<unsigned char>(q.back()))) q.pop_back();
                    if (q.size() >= 2) {
                        auto idxs = prayer_filtered_city_indices(q);
                        const auto& cities = prayer_preset_cities();
                        if (!idxs.empty() && idxs.front() >= 0 && idxs.front() < static_cast<int>(cities.size())) {
                            const auto& c = cities[static_cast<size_t>(idxs.front())];
                            prayer_.city_offset_min = c.offset_min;
                            prayer_select_city(prayer_, c.name, c.offset_min, true);
                        } else {
                            prayer_.city_offset_min = 0;
                            prayer_select_city(prayer_, q, 0, true);
                        }
                        release_notch_text_input_if_unfocused();
                        sync_store_section_to_host("prayer");
                        render_frame();
                    }
                    return 0;
                }
                if (ch == L'\b') {
                    notch_pop_utf8_codepoint(prayer_.city_query);
                    prayer_.search_scroll_y = 0.0f;
                    render_frame(); return 0;
                }
                if (ch >= 0x20 && ch != 0x7F && prayer_.city_query.size() < 48) {
                    prayer_.city_query += notch_utf16_char_to_utf8(ch);
                    prayer_.search_scroll_y = 0.0f;
                    render_frame(); return 0;
                }
            }
            if (expanded_ && frame_state_.current_tab_idx == 8 && !frame_state_.notif_active && !frame_state_.settings_active && clip_.search_focused) {
                wchar_t ch = static_cast<wchar_t>(wp);
                if (ch == L'\b') {
                    notch_pop_utf8_codepoint(clip_.search_query);
                    clip_.scroll_target_y = 0.0f; clip_.scroll_y = 0.0f;
                    render_frame(); return 0;
                }
                if (ch >= 0x20 && ch != 0x7F && clip_.search_query.size() < 64) {
                    clip_.search_query += notch_utf16_char_to_utf8(ch);
                    clip_.scroll_target_y = 0.0f; clip_.scroll_y = 0.0f;
                    render_frame(); return 0;
                }
            }
            if (expanded_ && frame_state_.current_tab_idx == 7 && !frame_state_.notif_active && !frame_state_.settings_active && notes_.focused_field != NotchNoteEditField::None) {
                wchar_t ch = static_cast<wchar_t>(wp);
                if (notes_.focused_field == NotchNoteEditField::Body) {
                    if (auto* n = notes_find_by_id(notes_, notes_.editing_note_id); n && n->is_checklist) {
                        int idx = std::clamp(notes_.focused_check_idx, 0, std::max(0, static_cast<int>(n->checklist.size()) - 1));
                        if (!n->checklist.empty()) {
                            auto& item = n->checklist[static_cast<size_t>(idx)];
                            if (ch == L'\r') {
                                n->checklist.insert(n->checklist.begin() + idx + 1, { notes_.next_id++, "", false });
                                notes_.focused_check_idx = idx + 1;
                                sync_store_section_to_host("notes");
                                render_frame(); return 0;
                            }
                            if (ch == L'\b') {
                                if (!item.text.empty()) notch_pop_utf8_codepoint(item.text);
                                else if (n->checklist.size() > 1) {
                                    n->checklist.erase(n->checklist.begin() + idx);
                                    notes_.focused_check_idx = std::max(0, idx - 1);
                                }
                                sync_store_section_to_host("notes");
                                render_frame(); return 0;
                            }
                            if (ch >= 0x20 && ch != 0x7F && item.text.size() < 120) {
                                item.text += notch_utf16_char_to_utf8(ch);
                                sync_store_section_to_host("notes");
                                render_frame(); return 0;
                            }
                        }
                    }
                }
                std::string* target = nullptr;
                const bool is_search = (notes_.focused_field == NotchNoteEditField::Search);
                if (is_search) target = &notes_.search_query;
                else if (auto* n = notes_find_by_id(notes_, notes_.editing_note_id)) {
                    target = (notes_.focused_field == NotchNoteEditField::Title) ? &n->title : &n->content;
                }
                if (target) {
                    if (ch == L'\r') {
                        if (notes_.focused_field == NotchNoteEditField::Body) {
                            target->push_back('\n');
                            sync_store_section_to_host("notes");
                        } else if (notes_.focused_field == NotchNoteEditField::Title) {
                            notes_.focused_field = NotchNoteEditField::Body;
                            sync_store_section_to_host("notes");
                        }
                        render_frame(); return 0;
                    }
                    if (ch == L'\b') {
                        notch_pop_utf8_codepoint(*target);
                        if (!is_search) sync_store_section_to_host("notes");
                        render_frame(); return 0;
                    }
                    if (ch >= 0x20 && ch != 0x7F && target->size() < 600) {
                        *target += notch_utf16_char_to_utf8(ch);
                        if (!is_search) sync_store_section_to_host("notes");
                        render_frame(); return 0;
                    }
                }
            }
            if (expanded_ && frame_state_.current_tab_idx == 2 && !frame_state_.notif_active && !frame_state_.settings_active && (todo_.composer_open || todo_.editing_task_id >= 0)) {
                wchar_t ch = static_cast<wchar_t>(wp);
                std::string& buf = (todo_.editing_task_id >= 0) ? todo_.editing_text : todo_.composer_text;
                if (ch == L'\r') {
                    if (todo_.editing_task_id >= 0) todo_commit_inline_edit(todo_);
                    else todo_add_from_composer(todo_);
                    sync_store_section_to_host("todos");
                    render_frame();
                    return 0;
                }
                if (ch == L'\b') {
                    notch_pop_utf8_codepoint(buf);
                    render_frame();
                    return 0;
                }
                if (ch >= 0x20 && ch != 0x7F && buf.size() < 120) {
                    buf += notch_utf16_char_to_utf8(ch);
                    render_frame();
                    return 0;
                }
            }
            break;

        case WM_KEYDOWN:
            if (!expanded_ && is_quick_capture_active()) {
                if (wp == VK_ESCAPE) {
                    close_quick_capture();
                    return 0;
                }
                if (quick_capture_.saved) {
                    uint64_t now = GetTickCount64();
                    if (wp == VK_RETURN && (now - quick_capture_.saved_at_ms >= 250)) {
                        close_quick_capture();
                        return 0;
                    }
                    if (quick_capture_.kind == NotchQuickCaptureKind::QuickTodo) {
                        std::vector<int> upcoming_ids = quick_todo_upcoming_ids(todo_);
                        if (!upcoming_ids.empty()) {
                            if (wp == VK_DOWN) {
                                quick_capture_.selected_idx = std::min<int>(static_cast<int>(upcoming_ids.size()) - 1, quick_capture_.selected_idx + 1);
                                quick_capture_.auto_close_at_ms = now + 5000;
                                render_frame();
                                return 0;
                            }
                            if (wp == VK_UP) {
                                quick_capture_.selected_idx = std::max(0, quick_capture_.selected_idx - 1);
                                quick_capture_.auto_close_at_ms = now + 5000;
                                render_frame();
                                return 0;
                            }
                            if (wp == VK_SPACE) {
                                int idx = std::clamp(quick_capture_.selected_idx, 0, static_cast<int>(upcoming_ids.size()) - 1);
                                todo_toggle_item(todo_, upcoming_ids[static_cast<size_t>(idx)]);
                                sync_store_section_to_host("todos");
                                if (settings_.sound_fx) emit_action("play_sound", "task_complete");
                                quick_capture_.auto_close_at_ms = now + 5000;
                                render_frame();
                                return 0;
                            }
                        }
                    }
                }
                return 0;
            }
            if (!expanded_ && prayer_toast_.active && wp == VK_ESCAPE) {
                emit_action("stop_adzan");
                prayer_toast_.active = false;
                set_hit_region_for_state(false);
                update_spring_targets(false);
                start_anim_timer();
                return 0;
            }
            if (expanded_ && frame_state_.settings_active) {
                if (wp == VK_ESCAPE) {
                    set_active_tab(frame_state_.current_tab_idx);
                    return 0;
                }
                return 0;
            }
            if (expanded_ && frame_state_.current_tab_idx == kNotchAiChatTabId && !frame_state_.notif_active && !frame_state_.settings_active &&
                (ai_chat_.model_dropdown_open || ai_chat_.history_open || ai_chat_.input_focused || ai_chat_.tall_expanded)) {
                if (wp == VK_ESCAPE) {
                    if (ai_chat_.model_dropdown_open) {
                        ai_chat_.model_dropdown_open = false;
                    } else if (ai_chat_.history_open) {
                        ai_chat_.history_open = false;
                    } else if (ai_chat_.input_focused) {
                        ai_chat_.input_focused = false;
                        ai_chat_.input_all_selected = false;
                        release_notch_text_input_if_unfocused();
                    } else if (ai_chat_.tall_expanded) {
                        set_ai_chat_tall_expanded(false);
                    }
                    render_frame();
                    return 0;
                }
                if (ai_chat_.input_focused) {
                    bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
                    if (ctrl && wp == 'A') {
                        ai_chat_.input_all_selected = !ai_chat_.input_text.empty();
                        ai_chat_.input_cursor = ai_chat_.input_text.size();
                        render_frame(); return 0;
                    }
                    if (ctrl && wp == 'C' && ai_chat_.input_all_selected && !ai_chat_.input_text.empty()) {
                        notch_copy_text_to_clipboard(hwnd_, ai_chat_.input_text);
                        return 0;
                    }
                    if (wp == VK_LEFT) {
                        ai_chat_.input_all_selected = false;
                        ai_chat_.input_cursor = ai_utf8_prev_cp(ai_chat_.input_text, ai_chat_.input_cursor);
                        render_frame(); return 0;
                    }
                    if (wp == VK_RIGHT) {
                        ai_chat_.input_all_selected = false;
                        ai_chat_.input_cursor = ai_utf8_next_cp(ai_chat_.input_text, ai_chat_.input_cursor);
                        render_frame(); return 0;
                    }
                    if (wp == VK_HOME) {
                        ai_chat_.input_all_selected = false;
                        ai_chat_.input_cursor = 0;
                        render_frame(); return 0;
                    }
                    if (wp == VK_END) {
                        ai_chat_.input_all_selected = false;
                        ai_chat_.input_cursor = ai_chat_.input_text.size();
                        render_frame(); return 0;
                    }
                    if (wp == VK_DELETE) {
                        ai_input_delete_fwd(ai_chat_);
                        render_frame(); return 0;
                    }
                }
                return 0;
            }
            if (expanded_ && frame_state_.current_tab_idx == 10 && !frame_state_.notif_active &&
                prayer_.sub_view != NotchPrayerSubView::Main) {
                if (wp == VK_ESCAPE) {
                    prayer_.sub_view = NotchPrayerSubView::Main;
                    prayer_.search_focused = false;
                    prayer_.audio_preview_playing = false;
                    release_notch_text_input_if_unfocused();
                    render_frame();
                    return 0;
                }
                return 0;
            }
            if (expanded_ && frame_state_.current_tab_idx == 9 && !frame_state_.notif_active &&
                water_.sub_view != NotchWaterSubView::Capsule) {
                if (wp == VK_ESCAPE) {
                    water_.sub_view = NotchWaterSubView::Capsule;
                    water_.confirm_reset = false;
                    render_frame();
                    return 0;
                }
                return 0;
            }
            if (expanded_ && frame_state_.current_tab_idx == 8 && !frame_state_.notif_active && !frame_state_.settings_active && clip_.search_focused) {
                if (wp == VK_ESCAPE) {
                    clip_.search_focused = false;
                    release_notch_text_input_if_unfocused();
                    render_frame();
                    return 0;
                }
                return 0;
            }
            if (expanded_ && frame_state_.current_tab_idx == 7 && !frame_state_.notif_active &&
                (notes_.editing_note_id >= 0 || notes_.focused_field != NotchNoteEditField::None)) {
                if (wp == VK_ESCAPE) {
                    notes_.editing_note_id = -1;
                    notes_.focused_field = NotchNoteEditField::None;
                    notes_.focused_check_idx = -1;
                    release_notch_text_input_if_unfocused();
                    sync_frame_visibility();
                    render_frame();
                    return 0;
                }
                return 0;
            }
            if (expanded_ && frame_state_.current_tab_idx == 2 && !frame_state_.notif_active && !frame_state_.settings_active && (todo_.composer_open || todo_.editing_task_id >= 0)) {
                if (wp == VK_ESCAPE) {
                    todo_.composer_open = false;
                    todo_.composer_text.clear();
                    todo_.editing_task_id = -1;
                    todo_.editing_text.clear();
                    release_notch_text_input_if_unfocused();
                    render_frame();
                    return 0;
                }
                return 0;
            }
            if (demo_mode_) {
                if (wp == VK_ESCAPE) { PostQuitMessage(0); return 0; }
                if (wp == 'S') { handle_demo_button(0); return 0; }
                if (wp == 'P') { handle_demo_button(1); return 0; }
                if (wp == 'I') { handle_demo_button(2); return 0; }
                if (wp == 'H' || wp == 'V') {
                    set_expanded(false);
                    trigger_hud(NotchHudKind::Volume, media_.volume_pct, media_.volume_pct == 0, "Volume", 2600);
                    return 0;
                }
                if (wp == 'B') {
                    set_expanded(false);
                    trigger_hud(NotchHudKind::Brightness, control_.brightness_pct, false, tr("Kecerahan", "Brightness"), 2600);
                    return 0;
                }
                if (wp == '1') {
                    set_expanded(false);
                    int c = demo_notif_cycle_++ % 5;
                    if (c == 0) show_idle_notif(NotchIdleNotifKind::Message, "WhatsApp", "Budi Santoso", "Gas review build native C++ sore ini!", false, 5000);
                    else if (c == 1) show_idle_notif(NotchIdleNotifKind::Clipboard, "", tr("Disalin ke Papan Klip", "Copied to Clipboard"), tr("Teks", "Text"), true, 3200);
                    else if (c == 2) show_idle_notif(NotchIdleNotifKind::Greeting, "", tr("Halo, Faiz", "Hi, Faiz"), tr("Selamat Sore!", "Good Afternoon!"), false, 6000, false);
                    else if (c == 3) show_idle_notif(NotchIdleNotifKind::Device, "", "AirPods Pro", tr("Terhubung · 92%", "Connected · 92%"), true, 3600);
                    else { idle_notif_.kind = NotchIdleNotifKind::None; set_hit_region_for_state(false); update_spring_targets(false); start_anim_timer(); }
                    return 0;
                }
                if (wp == '2') {
                    set_expanded(false);
                    int c = demo_water_cycle_++ % 5;
                    if (c == 0) show_water_toast(NotchWaterToastKind::TimeToDrink, 250, 9000);
                    else if (c == 1) show_water_toast(NotchWaterToastKind::Logged, 250, 5000);
                    else if (c == 2) show_water_toast(NotchWaterToastKind::StreakThreatened, 250, 9000);
                    else if (c == 3) show_water_toast(NotchWaterToastKind::StreakIncreased, 250, 6000);
                    else { water_toast_.kind = NotchWaterToastKind::None; set_hit_region_for_state(false); update_spring_targets(false); start_anim_timer(); }
                    return 0;
                }
                if (wp == '3') {
                    set_expanded(false);
                    int c = demo_prayer_cycle_++ % 3;
                    if (c == 0) show_prayer_toast(false, 1, 5, 10000);
                    else if (c == 1) show_prayer_toast(true, 1, 0, 15000);
                    else { prayer_toast_.active = false; set_hit_region_for_state(false); update_spring_targets(false); start_anim_timer(); }
                    return 0;
                }
                if (wp == '4') {
                    set_expanded(false);
                    pomo_alert_.active = !pomo_alert_.active;
                    if (pomo_alert_.active) {
                        pomo_alert_ = NotchPomoAlertState{ true, true, 5, 2, 4, 50, "Polish Gili Native Notch" };
                    }
                    set_hit_region_for_state(false);
                    update_spring_targets(false);
                    start_anim_timer();
                    return 0;
                }
                if (wp == '5') {
                    media_.is_playing = !media_.is_playing;
                    idle_.media_playing = media_.is_playing;
                    ensure_media_timer_state();
                    if (!expanded_) { set_hit_region_for_state(false); update_spring_targets(false); start_anim_timer(); }
                    else render_frame();
                    return 0;
                }
                if (wp == '6') {
                    media_.show_lyrics = !media_.show_lyrics;
                    if (!expanded_) { set_hit_region_for_state(false); update_spring_targets(false); start_anim_timer(); }
                    else render_frame();
                    return 0;
                }
                if (wp == '7') {
                    pomo_.is_running = !pomo_.is_running;
                    pomo_.settings.show_idle_timer = true;
                    if (!expanded_) { set_hit_region_for_state(false); update_spring_targets(false); start_anim_timer(); }
                    else render_frame();
                    return 0;
                }
                if (wp == '8') {
                    open_quick_capture(NotchQuickCaptureKind::QuickTodo, "CTRL ALT T");
                    return 0;
                }
                if (wp == '9') {
                    open_quick_capture(NotchQuickCaptureKind::QuickNote, "CTRL SHIFT N");
                    return 0;
                }
                if (wp == VK_LEFT) { set_active_tab(neighbor_tab(-1)); return 0; }
                if (wp == VK_RIGHT) { set_active_tab(neighbor_tab(1)); return 0; }
                if (wp == VK_SPACE) { set_expanded(!expanded_); return 0; }
            }
            break;

        case WM_DISPLAYCHANGE:
            BackdropCapture::invalidate_all_shared_dxgi(450);
            return 0;

        case WM_DPICHANGED: {
            float new_dpr = std::max(1.0f, static_cast<float>(HIWORD(wp)) / 96.0f);
            if (std::abs(new_dpr - dpr_) > 0.01f) {
                dpr_ = new_dpr;
                update_window_placement();
                set_hit_region_for_state(expanded_);
                render_frame();
            }
            return 0;
        }

        case WM_DWMCOMPOSITIONCHANGED: {
            enable_notch_host_backdrop_dwm(hwnd_);
            os_backdrop_allowed_ = query_os_host_backdrop_allowed();
            liquid_glass_.on_device_lost();
            last_optical_active_ = false;
            blur_brush_ = nullptr;
            has_cached_clip_ = false;
            render_frame();
            return 0;
        }

        case WM_POWERBROADCAST: {
            bool prev = os_backdrop_allowed_;
            os_backdrop_allowed_ = query_os_host_backdrop_allowed();
            if (prev != os_backdrop_allowed_) {
                blur_brush_ = nullptr;
                has_cached_clip_ = false;
                render_frame();
            }
            return 0;
        }

        case WM_SETTINGCHANGE:
        case WM_THEMECHANGED: {
            if (msg == WM_SETTINGCHANGE && wp == SPI_SETDESKWALLPAPER) {
                liquid_glass_.invalidate_wallpaper();
            }
            bool prev_bd = os_backdrop_allowed_;
            os_backdrop_allowed_ = query_os_host_backdrop_allowed();
            refresh_os_light_theme();
            if (prev_bd != os_backdrop_allowed_) {
                blur_brush_ = nullptr;
                has_cached_clip_ = false;
            }
            if (cfg_.theme_mode == NotchThemeMode::Auto || prev_bd != os_backdrop_allowed_) {
                render_frame();
            }
            return 0;
        }

        case WM_DESTROY:
            if (!is_secondary_instance_) {
                RemoveClipboardFormatListener(hwnd_);
            }
            stop_anim_timer();
            if (media_timer_active_) {
                KillTimer(hwnd_, kNotchMediaTimerId);
                media_timer_active_ = false;
            }
            if (compact_hover_timer_active_) {
                KillTimer(hwnd_, kNotchCompactHoverTimerId);
                compact_hover_timer_active_ = false;
            }
            if (click_outside_timer_active_) {
                KillTimer(hwnd_, kNotchClickOutsideTimerId);
                click_outside_timer_active_ = false;
            }
            stop_queue_replay();
            cancel_auto_collapse();
            KillTimer(hwnd_, kNotchForegroundTimerId);
            KillTimer(hwnd_, kNotchClockTimerId);
            KillTimer(hwnd_, kNotchRevealFallbackTimerId);
            KillTimer(hwnd_, kNotchHudExpiryTimerId);
            set_optical_capture_timer(0);
            KillTimer(hwnd_, kNotchCaptureDetectTimerId);
            liquid_glass_.shutdown(hwnd_);
            last_optical_active_ = false;
            smtc_monitor_.stop();
            lyrics_fetcher_.stop();
            shutdown_vsync_thread();
            detach_dcomp();
            if (ole_drop_target_) {
                ole_drop_target_->detach();
            }
            if (hwnd_ && ole_drop_registered_) {
                RevokeDragDrop(hwnd_);
                ole_drop_registered_ = false;
            }
            if (ole_drop_target_) {
                ole_drop_target_->Release();
                ole_drop_target_ = nullptr;
            }
            hwnd_ = nullptr;
            break;
    }
    return DefWindowProcW(hwnd_, msg, wp, lp);
}

} // namespace gili
