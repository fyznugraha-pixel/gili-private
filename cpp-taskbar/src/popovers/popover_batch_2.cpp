#include "popovers/popover_types.h"
#include "core/i18n.h"

#include <Windows.h>
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace gili {

namespace {

std::string wide_to_utf8_local(const std::wstring& ws) {
    if (ws.empty()) return {};
    int needed = WideCharToMultiByte(CP_UTF8, 0, ws.c_str(), static_cast<int>(ws.size()), nullptr, 0, nullptr, nullptr);
    if (needed <= 0) return {};
    std::string out(static_cast<size_t>(needed), '\0');
    WideCharToMultiByte(CP_UTF8, 0, ws.c_str(), static_cast<int>(ws.size()), out.data(), needed, nullptr, nullptr);
    return out;
}

std::wstring get_env_wide(const wchar_t* name) {
    wchar_t buf[MAX_PATH * 2]{};
    DWORD n = GetEnvironmentVariableW(name, buf, static_cast<DWORD>(std::size(buf)));
    if (n == 0 || n >= std::size(buf)) return {};
    return std::wstring(buf, n);
}

std::string resolve_screenshots_folder() {
    std::wstring prof = get_env_wide(L"USERPROFILE");
    if (!prof.empty()) {
        std::wstring ss = prof + L"\\Pictures\\Screenshots";
        DWORD attr = GetFileAttributesW(ss.c_str());
        if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY)) return wide_to_utf8_local(ss);
        std::wstring pic = prof + L"\\Pictures";
        DWORD pattr = GetFileAttributesW(pic.c_str());
        if (pattr != INVALID_FILE_ATTRIBUTES && (pattr & FILE_ATTRIBUTE_DIRECTORY)) return wide_to_utf8_local(pic);
    }
    return "explorer.exe";
}

std::string resolve_known_app_exe(const std::string& app_key) {
    auto exists_file = [](const std::wstring& p) -> bool {
        DWORD a = GetFileAttributesW(p.c_str());
        return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
    };
    std::wstring la = get_env_wide(L"LOCALAPPDATA");
    std::wstring ra = get_env_wide(L"APPDATA");

    if (app_key == "vscode") {
        std::wstring p1 = la + L"\\Programs\\Microsoft VS Code\\Code.exe";
        if (exists_file(p1)) return wide_to_utf8_local(p1);
        std::wstring pf = L"C:\\Program Files\\Microsoft VS Code\\Code.exe";
        if (exists_file(pf)) return wide_to_utf8_local(pf);
        std::wstring p2 = la + L"\\Programs\\Antigravity\\Antigravity.exe";
        if (exists_file(p2)) return wide_to_utf8_local(p2);
    } else if (app_key == "chrome") {
        std::wstring pf1 = L"C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe";
        if (exists_file(pf1)) return wide_to_utf8_local(pf1);
        std::wstring pf2 = L"C:\\Program Files (x86)\\Google\\Chrome\\Application\\chrome.exe";
        if (exists_file(pf2)) return wide_to_utf8_local(pf2);
        std::wstring p1 = la + L"\\Google\\Chrome\\Application\\chrome.exe";
        if (exists_file(p1)) return wide_to_utf8_local(p1);
    } else if (app_key == "spotify") {
        std::wstring p1 = ra + L"\\Spotify\\Spotify.exe";
        if (exists_file(p1)) return wide_to_utf8_local(p1);
    } else if (app_key == "explorer") {
        return "C:\\Windows\\explorer.exe";
    }
    return "";
}

std::string fmt_num(double v) {
    if (!std::isfinite(v)) return "Error";
    char buf[48]{};
    std::snprintf(buf, sizeof(buf), "%.6g", v);
    return std::string(buf);
}

void calc_apply_key(CatalogPopoverState& st, const std::string& k) {
    if (k == "C") {
        st.calc_display = "0";
        st.calc_accum = 0.0;
        st.calc_op = 0;
        st.calc_fresh = true;
        return;
    }
    if (k == "BS") {
        if (!st.calc_fresh && st.calc_display.size() > 1) st.calc_display.pop_back();
        else st.calc_display = "0";
        return;
    }
    if (k == "+" || k == "-" || k == "*" || k == "/") {
        double cur = std::strtod(st.calc_display.c_str(), nullptr);
        if (st.calc_op != 0 && !st.calc_fresh) {
            if (st.calc_op == '+') st.calc_accum += cur;
            else if (st.calc_op == '-') st.calc_accum -= cur;
            else if (st.calc_op == '*') st.calc_accum *= cur;
            else if (st.calc_op == '/') st.calc_accum = (std::fabs(cur) > 1e-12) ? (st.calc_accum / cur) : 0.0;
            st.calc_display = fmt_num(st.calc_accum);
        } else {
            st.calc_accum = cur;
        }
        st.calc_op = k[0];
        st.calc_fresh = true;
        return;
    }
    if (k == "=") {
        double cur = std::strtod(st.calc_display.c_str(), nullptr);
        if (st.calc_op == '+') st.calc_accum += cur;
        else if (st.calc_op == '-') st.calc_accum -= cur;
        else if (st.calc_op == '*') st.calc_accum *= cur;
        else if (st.calc_op == '/') st.calc_accum = (std::fabs(cur) > 1e-12) ? (st.calc_accum / cur) : 0.0;
        else st.calc_accum = cur;
        st.calc_display = fmt_num(st.calc_accum);
        st.calc_op = 0;
        st.calc_fresh = true;
        return;
    }
    if (k == ".") {
        if (st.calc_fresh) { st.calc_display = "0."; st.calc_fresh = false; return; }
        if (st.calc_display.find('.') == std::string::npos) st.calc_display.push_back('.');
        return;
    }
    if (st.calc_fresh || st.calc_display == "0") {
        st.calc_display = k;
        st.calc_fresh = false;
    } else if (st.calc_display.size() < 14) {
        st.calc_display += k;
    }
}

} // namespace

ModuleSnapshot popover_build_class_schedule_snapshot(const CatalogPopoverState& st) {
    ModuleSnapshot snap = make_default_module_snapshot("jadwal_kelas");
    snap.items.clear();
    if (st.classes.empty()) {
        snap.primary_text = tr("Jadwal kelas", "Class Schedule");
        snap.secondary_text = tr("Kosong", "Empty");
        snap.badge_text = "0";
        snap.active = false;
        return snap;
    }
    const auto& first = st.classes[0];
    snap.primary_text = first.subject;
    if (!first.time.empty() && !first.room.empty()) {
        snap.secondary_text = first.time + " \xC2\xB7 " + first.room;
    } else if (!first.time.empty()) {
        snap.secondary_text = first.time;
    } else if (!first.room.empty()) {
        snap.secondary_text = first.room;
    } else {
        snap.secondary_text = tr("Hari ini", "Today");
    }
    snap.badge_text = std::to_string(st.classes.size());
    snap.active = true;
    for (size_t i = 0; i < st.classes.size(); ++i) {
        const auto& c = st.classes[i];
        std::string sub = c.time;
        if (!c.room.empty()) {
            sub += "|" + c.room;
        }
        snap.items.push_back({ "cls_" + std::to_string(i), c.subject, sub, false });
    }
    return snap;
}

float compute_class_schedule_popover_height(const CatalogPopoverState& st) {
    if (st.class_adding) {
        const size_t shown = std::min<size_t>(st.classes.size(), 3u);
        const float hint = st.classes.size() > 3u ? 16.0f : 0.0f;
        return 56.0f + static_cast<float>(shown) * 64.0f + hint + 166.0f + 14.0f;
    }
    if (st.classes.empty()) {
        return 56.0f + 106.0f + 62.0f;
    }
    const size_t shown = std::min<size_t>(st.classes.size(), 4u);
    const float hint = st.classes.size() > 4u ? 16.0f : 0.0f;
    return 56.0f + static_cast<float>(shown) * 64.0f + hint + 56.0f;
}

bool popover_commit_class_input(CatalogPopoverState& st) {
    auto trim = [](std::string s) {
        size_t a = s.find_first_not_of(" \t\r\n");
        if (a == std::string::npos) return std::string{};
        size_t b = s.find_last_not_of(" \t\r\n");
        return s.substr(a, b - a + 1);
    };
    std::string subj = trim(st.class_input_subject);
    if (subj.empty()) {
        st.class_active_field = 0;
        st.class_caret_visible = true;
        return false;
    }
    std::string tm = trim(st.class_input_time);
    std::string rm = trim(st.class_input_room);
    if (st.classes.size() >= 16) {
        st.classes.pop_back();
    }
    st.classes.push_back({ tm, subj, rm });
    st.class_adding = false;
    st.class_active_field = 0;
    st.class_input_subject.clear();
    st.class_input_time.clear();
    st.class_input_room.clear();
    return true;
}

float draw_popover_batch_2(
    const std::string& mod_id,
    FlyoutDrawCtx& ctx,
    CatalogPopoverState& st,
    std::vector<FlyoutHitControl>& ctrls,
    const PopoverActionFn& emit_act,
    const PopoverSnapshotEmitFn& emit_snap,
    const PopoverCloseFn& close_fn
) {
    const float x0 = 16.0f;
    const float x1 = ctx.width - 16.0f;
    const float w = x1 - x0;

    // 9. tangkap_layar
    if (mod_id == "tangkap_layar") {
        D2D1_COLOR_F acc = flyout_rgb(0xEC4899);
        popover_draw_header(ctx, tr("Tangkap Layar", "Screen Capture"), "Snipping", acc);
        const std::string ss_dir = resolve_screenshots_folder();
        struct ShotAction { const char* id; const char* title; const char* sub; std::string uri; };
        const ShotAction acts[3] = {
            { "snip", tr("Pilih Area (Snip)", "Select Area (Snip)"), tr("Buka Snipping Tool area bebas", "Open freeform Snipping Tool"), "ms-screenclip:" },
            { "tool", tr("Buka Snipping Tool", "Open Snipping Tool"), tr("Mode jendela, penuh, atau rekam", "Window, fullscreen, or record mode"), "ms-screensketch:" },
            { "folder", tr("Folder Tangkapan", "Screenshots Folder"), tr("Buka folder Pictures\\Screenshots", "Open Pictures\\Screenshots folder"), ss_dir },
        };
        float y = 58.0f;
        for (int i = 0; i < 3; ++i) {
            RectF rr{ x0, y, w, 54.0f };
            std::string cid = std::string("pop_shot_") + acts[i].id;
            flyout_draw_card(ctx, D2D1::RectF(rr.x, rr.y, rr.x + rr.width, rr.y + rr.height), 12.0f);
            if (ctx.hovered_id == cid) flyout_draw_row_bg(ctx, D2D1::RectF(rr.x, rr.y, rr.x + rr.width, rr.y + rr.height), 12.0f, false, true);
            flyout_draw_text(ctx, acts[i].title, D2D1::RectF(rr.x + 14.0f, rr.y + 8.0f, rr.x + rr.width - 14.0f, rr.y + 28.0f), 12.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text);
            flyout_draw_text(ctx, acts[i].sub, D2D1::RectF(rr.x + 14.0f, rr.y + 28.0f, rr.x + rr.width - 14.0f, rr.y + 46.0f), 10.5f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted);
            std::string uri = acts[i].uri;
            ctrls.push_back({ cid, rr, false, false, [close_fn, uri]() { close_fn(); popover_open_uri(uri); }, nullptr, nullptr });
            y += 62.0f;
        }
        return 0.0f;
    }

    // 10. peluncur_cepat
    if (mod_id == "peluncur_cepat") {
        D2D1_COLOR_F acc = flyout_rgb(0x3B82F6);
        popover_draw_header(ctx, tr("Peluncur Cepat", "Quick Launcher"), tr("6 alat", "6 tools"), acc);
        struct QuickTool { const char* name; const char* cmd; const char* icon_path; };
        const QuickTool tools[6] = {
            { "Terminal", "wt.exe", "C:\\Windows\\System32\\cmd.exe" },
            { "Notepad", "notepad.exe", "C:\\Windows\\System32\\notepad.exe" },
            { tr("Kalkulator", "Calculator"), "calc.exe", "C:\\Windows\\System32\\calc.exe" },
            { "Explorer", "explorer.exe", "C:\\Windows\\explorer.exe" },
            { "Task Mgr", "taskmgr.exe", "C:\\Windows\\System32\\Taskmgr.exe" },
            { "Settings", "ms-settings:", "C:\\Windows\\System32\\control.exe" },
        };
        float cw = (w - 16.0f) / 3.0f;
        float ch = 76.0f;
        for (int i = 0; i < 6; ++i) {
            int row = i / 3, col = i % 3;
            RectF rr{ x0 + col * (cw + 8.0f), 58.0f + row * (ch + 10.0f), cw, ch };
            std::string cid = "pop_ql_" + std::to_string(i);
            flyout_draw_card(ctx, D2D1::RectF(rr.x, rr.y, rr.x + rr.width, rr.y + rr.height), 12.0f);
            if (ctx.hovered_id == cid) flyout_draw_row_bg(ctx, D2D1::RectF(rr.x, rr.y, rr.x + rr.width, rr.y + rr.height), 12.0f, false, true);
            flyout_draw_real_app_icon(
                ctx,
                D2D1::RectF(rr.x + (cw - 32.0f) * 0.5f, rr.y + 12.0f, rr.x + (cw + 32.0f) * 0.5f, rr.y + 44.0f),
                std::string("ql_") + tools[i].cmd,
                "",
                tools[i].icon_path,
                0,
                tools[i].name,
                8.0f
            );
            flyout_draw_text(ctx, tools[i].name, D2D1::RectF(rr.x + 4.0f, rr.y + 48.0f, rr.x + cw - 4.0f, rr.y + ch - 6.0f), 11.0f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
            std::string cmd = tools[i].cmd;
            ctrls.push_back({ cid, rr, false, false, [close_fn, cmd]() { popover_open_uri(cmd); close_fn(); }, nullptr, nullptr });
        }
        return 0.0f;
    }

    // 11. hitung_mundur (target date countdown with interactive calendar picker)
    if (mod_id == "hitung_mundur") {
        popover_ensure_countdown_defaults(st);
        const PopoverCountdownInfo info = popover_compute_countdown_info(st.countdown_year, st.countdown_month, st.countdown_day);

        D2D1_COLOR_F acc = flyout_rgb(0x818CF8);
        if (info.diff_days == 0) acc = flyout_rgb(0x22C55E);
        else if (info.diff_days > 0 && info.diff_days <= 3) acc = flyout_rgb(0xEF4444);
        else if (info.diff_days < 0) acc = flyout_rgb(0x94A3B8);

        static const char* kMonthsId[12] = { "Januari", "Februari", "Maret", "April", "Mei", "Juni", "Juli", "Agustus", "September", "Oktober", "November", "Desember" };
        static const char* kMonthsEn[12] = { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" };
        static const char* kShortMonId[12] = { "Jan", "Feb", "Mar", "Apr", "Mei", "Jun", "Jul", "Agu", "Sep", "Okt", "Nov", "Des" };
        static const char* kShortMonEn[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
        static const char* kDaysId[7] = { "M", "S", "S", "R", "K", "J", "S" };
        static const char* kDaysEn[7] = { "S", "M", "T", "W", "T", "F", "S" };
        const char* const* kMonths = is_id_ui() ? kMonthsId : kMonthsEn;
        const char* const* kShortMon = is_id_ui() ? kShortMonId : kShortMonEn;
        const char* const* kDays = is_id_ui() ? kDaysId : kDaysEn;

        std::string hdr_badge;
        if (info.diff_days > 0) {
            hdr_badge = is_id_ui() ? ("H-" + std::to_string(info.diff_days)) : (std::to_string(info.diff_days) + "d left");
        } else if (info.diff_days == 0) {
            hdr_badge = tr("Hari ini!", "Today!");
        } else {
            hdr_badge = is_id_ui()
                ? ("Lewat " + std::to_string(-info.diff_days) + "h")
                : (std::to_string(-info.diff_days) + "d ago");
        }
        popover_draw_header(ctx, tr("Hitung Mundur", "Countdown"), hdr_badge, acc);

        // Hero countdown summary card
        D2D1_RECT_F hero = D2D1::RectF(x0, 52.0f, x1, 120.0f);
        flyout_draw_card(ctx, hero, 14.0f);

        std::string big_txt;
        std::string sub_txt;
        if (info.diff_days > 0) {
            big_txt = std::to_string(info.diff_days) + (is_id_ui() ? " Hari" : (info.diff_days == 1 ? " Day" : " Days"));
            char buf[64]{};
            if (is_id_ui()) {
                std::snprintf(buf, sizeof(buf), "%dh %02dj %02dm %02dd lagi", info.rem_days, info.rem_hours, info.rem_mins, info.rem_secs);
            } else {
                std::snprintf(buf, sizeof(buf), "%dd %02dh %02dm %02ds left", info.rem_days, info.rem_hours, info.rem_mins, info.rem_secs);
            }
            sub_txt = buf;
        } else if (info.diff_days == 0) {
            big_txt = tr("Hari Ini!", "Today!");
            sub_txt = tr("Target tanggal tercapai", "Target date reached");
        } else {
            int passed = -info.diff_days;
            big_txt = is_id_ui()
                ? ("Lewat " + std::to_string(passed) + " Hari")
                : (std::to_string(passed) + (passed == 1 ? " Day Ago" : " Days Ago"));
            sub_txt = tr("Pilih tanggal baru di bawah", "Pick a new target date below");
        }

        const int t_mon_idx = std::clamp(st.countdown_month - 1, 0, 11);
        std::string target_pill = std::to_string(st.countdown_day) + " " + kShortMon[t_mon_idx] + " " + std::to_string(st.countdown_year);

        flyout_draw_text(ctx, big_txt, D2D1::RectF(x0 + 14.0f, 58.0f, x1 - 104.0f, 86.0f), 20.0f, DWRITE_FONT_WEIGHT_BOLD, ctx.pal.text);
        flyout_draw_text(ctx, sub_txt, D2D1::RectF(x0 + 14.0f, 86.0f, x1 - 14.0f, 102.0f), 10.5f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text_muted);

        // Target date badge chip (clicking jumps calendar view back to selected target month)
        RectF date_chip{ x1 - 98.0f, 60.0f, 86.0f, 22.0f };
        flyout_draw_chip(ctx, D2D1::RectF(date_chip.x, date_chip.y, date_chip.x + date_chip.width, date_chip.y + date_chip.height), 7.0f, ctx.hovered_id == "pop_cd_jump", false);
        flyout_draw_text(ctx, target_pill, D2D1::RectF(date_chip.x + 2.0f, date_chip.y, date_chip.x + date_chip.width - 2.0f, date_chip.y + date_chip.height), 9.8f, DWRITE_FONT_WEIGHT_SEMI_BOLD, acc, DWRITE_TEXT_ALIGNMENT_CENTER);
        ctrls.push_back({ "pop_cd_jump", date_chip, false, false, [&st]() {
            st.countdown_view_year = st.countdown_year;
            st.countdown_view_month = st.countdown_month;
            st.countdown_editing_title = false;
        }, nullptr, nullptr });

        popover_draw_progress_bar(ctx, D2D1::RectF(x0 + 14.0f, 108.0f, x1 - 14.0f, 113.0f), info.progress, acc);

        // Editable event title input
        RectF title_r{ x0, 128.0f, w, 30.0f };
        flyout_draw_card(ctx, D2D1::RectF(title_r.x, title_r.y, title_r.x + title_r.width, title_r.y + title_r.height), 9.0f);
        if (st.countdown_editing_title) {
            winrt::com_ptr<ID2D1SolidColorBrush> br;
            if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(acc, br.put())) && br) {
                ctx.dc->DrawRoundedRectangle(
                    D2D1::RoundedRect(D2D1::RectF(title_r.x + 0.5f, title_r.y + 0.5f, title_r.x + title_r.width - 0.5f, title_r.y + title_r.height - 0.5f), 9.0f, 9.0f),
                    br.get(), 1.3f
                );
            }
        }
        const bool has_title = !st.countdown_title.empty();
        std::string shown_title = has_title
            ? (st.countdown_title + (st.countdown_editing_title && st.countdown_caret_visible ? "|" : ""))
            : (st.countdown_editing_title ? (st.countdown_caret_visible ? "|" : "") : std::string(tr("Nama acara (klik untuk ketik)...", "Event name (click to type)...")));
        const float title_right = has_title ? (x1 - 30.0f) : (x1 - 10.0f);
        flyout_draw_text(
            ctx,
            shown_title,
            D2D1::RectF(x0 + 10.0f, title_r.y, title_right, title_r.y + title_r.height),
            11.2f,
            has_title ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_REGULAR,
            has_title || st.countdown_editing_title ? ctx.pal.text : ctx.pal.text_muted
        );
        RectF title_hit{ title_r.x, title_r.y, has_title ? (w - 28.0f) : w, title_r.height };
        ctrls.push_back({ "pop_cd_title", title_hit, false, false, [&st]() {
            st.countdown_editing_title = true;
            st.countdown_caret_visible = true;
        }, nullptr, nullptr });
        if (has_title) {
            RectF clr_r{ x1 - 24.0f, title_r.y + 5.0f, 20.0f, 20.0f };
            flyout_draw_chip(ctx, D2D1::RectF(clr_r.x, clr_r.y, clr_r.x + clr_r.width, clr_r.y + clr_r.height), 6.0f, ctx.hovered_id == "pop_cd_clr", false);
            flyout_draw_text(ctx, "x", D2D1::RectF(clr_r.x, clr_r.y - 1.0f, clr_r.x + clr_r.width, clr_r.y + clr_r.height), 10.5f, DWRITE_FONT_WEIGHT_BOLD, ctx.pal.text_muted, DWRITE_TEXT_ALIGNMENT_CENTER);
            ctrls.push_back({ "pop_cd_clr", clr_r, false, false, [&st, emit_snap]() {
                st.countdown_title.clear();
                emit_snap(popover_build_countdown_snapshot(st));
            }, nullptr, nullptr });
        }

        // Interactive Month/Year calendar picker header
        const int v_mon_idx = std::clamp(st.countdown_view_month - 1, 0, 11);
        std::string ym_lbl = std::string(kMonths[v_mon_idx]) + " " + std::to_string(st.countdown_view_year);
        flyout_draw_text(ctx, ym_lbl, D2D1::RectF(x0 + 2.0f, 168.0f, x1 - 58.0f, 192.0f), 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text);

        RectF prev_r{ x1 - 52.0f, 168.0f, 24.0f, 24.0f };
        RectF next_r{ x1 - 24.0f, 168.0f, 24.0f, 24.0f };
        flyout_draw_chip(ctx, D2D1::RectF(prev_r.x, prev_r.y, prev_r.x + 24.0f, prev_r.y + 24.0f), 7.0f, ctx.hovered_id == "pop_cd_mp", false);
        flyout_draw_chip(ctx, D2D1::RectF(next_r.x, next_r.y, next_r.x + 24.0f, next_r.y + 24.0f), 7.0f, ctx.hovered_id == "pop_cd_mn", false);
        flyout_draw_chevron_left(ctx, prev_r.x + 12.0f, prev_r.y + 12.0f, 10.0f, ctx.pal.text);
        flyout_draw_chevron_right(ctx, next_r.x + 12.0f, next_r.y + 12.0f, 10.0f, ctx.pal.text);
        ctrls.push_back({ "pop_cd_mp", prev_r, false, false, [&st]() {
            if (st.countdown_view_year > 1970 || st.countdown_view_month > 1) {
                if (--st.countdown_view_month < 1) { st.countdown_view_month = 12; --st.countdown_view_year; }
            }
            st.countdown_editing_title = false;
        }, nullptr, nullptr });
        ctrls.push_back({ "pop_cd_mn", next_r, false, false, [&st]() {
            if (st.countdown_view_year < 2199 || st.countdown_view_month < 12) {
                if (++st.countdown_view_month > 12) { st.countdown_view_month = 1; ++st.countdown_view_year; }
            }
            st.countdown_editing_title = false;
        }, nullptr, nullptr });

        // Day-of-week headers
        const D2D1_COLOR_F red_col = ctx.pal.is_light ? flyout_rgb(0xDC2626) : flyout_rgb(0xF87171);
        const float cw = w / 7.0f;
        for (int c = 0; c < 7; ++c) {
            D2D1_COLOR_F hc = (c == 0) ? red_col : ctx.pal.text_muted;
            flyout_draw_text(ctx, kDays[c], D2D1::RectF(x0 + c * cw, 196.0f, x0 + (c + 1) * cw, 212.0f), 9.8f, DWRITE_FONT_WEIGHT_BOLD, hc, DWRITE_TEXT_ALIGNMENT_CENTER);
        }

        // Calendar grid math (exact Gregorian)
        auto days_in_m = [](int y, int m) -> int {
            static const int kD[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
            int d = kD[std::clamp(m - 1, 0, 11)];
            if (m == 2 && ((y % 4 == 0 && y % 100 != 0) || (y % 400 == 0))) d = 29;
            return d;
        };
        auto dow_first = [](int y, int m) -> int {
            int yy = y - (m <= 2 ? 1 : 0);
            int era = (yy >= 0 ? yy : yy - 399) / 400;
            unsigned yoe = static_cast<unsigned>(yy - era * 400);
            unsigned doy = (153u * static_cast<unsigned>(m + (m > 2 ? -3 : 9)) + 2u) / 5u;
            unsigned doe = yoe * 365u + yoe / 4u - yoe / 100u + doy;
            int64_t serial = static_cast<int64_t>(era) * 146097 + static_cast<int64_t>(doe) - 719468;
            int r = static_cast<int>((serial + 4) % 7);
            return (r < 0) ? (r + 7) : r;
        };

        SYSTEMTIME now{};
        GetLocalTime(&now);
        const int first_dow = dow_first(st.countdown_view_year, st.countdown_view_month);
        const int dim = days_in_m(st.countdown_view_year, st.countdown_view_month);
        const int num_rows = (first_dow + dim + 6) / 7;
        const float grid_top = 214.0f;
        const float row_h = 24.0f;

        for (int d = 1; d <= dim; ++d) {
            int cell = first_dow + d - 1;
            int row = cell / 7;
            int col = cell % 7;
            float cx = x0 + col * cw;
            float cy = grid_top + row * row_h;
            bool is_target = (st.countdown_view_year == st.countdown_year && st.countdown_view_month == st.countdown_month && d == st.countdown_day);
            bool is_today = (st.countdown_view_year == now.wYear && st.countdown_view_month == now.wMonth && d == now.wDay);
            std::string did = "pop_cd_d_" + std::to_string(d);

            if (is_target) {
                winrt::com_ptr<ID2D1SolidColorBrush> br;
                if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(acc, br.put())) && br) {
                    ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx + cw * 0.5f, cy + 11.0f), 10.5f, 10.5f), br.get());
                }
            } else if (is_today || ctx.hovered_id == did) {
                winrt::com_ptr<ID2D1SolidColorBrush> br;
                D2D1_COLOR_F ring = is_today ? flyout_rgb(0x38BDF8) : ctx.pal.card_border;
                if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(ring, br.put())) && br) {
                    ctx.dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx + cw * 0.5f, cy + 11.0f), 10.0f, 10.0f), br.get(), is_today ? 1.3f : 0.9f);
                }
            }

            D2D1_COLOR_F dcol = is_target ? ctx.pal.accent_text : (col == 0 ? red_col : ctx.pal.text);
            DWRITE_FONT_WEIGHT dw = (is_target || is_today) ? DWRITE_FONT_WEIGHT_BOLD : DWRITE_FONT_WEIGHT_REGULAR;
            flyout_draw_text(ctx, std::to_string(d), D2D1::RectF(cx, cy, cx + cw, cy + 22.0f), 10.8f, dw, dcol, DWRITE_TEXT_ALIGNMENT_CENTER);

            int sel_day = d;
            ctrls.push_back({ did, RectF{ cx, cy, cw, row_h }, false, false, [&st, emit_snap, sel_day]() {
                st.countdown_year = st.countdown_view_year;
                st.countdown_month = st.countdown_view_month;
                st.countdown_day = sel_day;
                st.countdown_editing_title = false;
                emit_snap(popover_build_countdown_snapshot(st));
            }, nullptr, nullptr });
        }

        // Quick offset preset row (+7d, +14d, +30d, +90d)
        const float quick_y = grid_top + static_cast<float>(num_rows) * row_h + 10.0f;
        static const int kOffsets[4] = { 7, 14, 30, 90 };
        const float qw = (w - 18.0f) / 4.0f;
        for (int i = 0; i < 4; ++i) {
            RectF qr{ x0 + static_cast<float>(i) * (qw + 6.0f), quick_y, qw, 26.0f };
            std::string cid = "pop_cd_q" + std::to_string(i);
            bool sel = (info.diff_days == kOffsets[i]);
            flyout_draw_tile_bg(ctx, D2D1::RectF(qr.x, qr.y, qr.x + qr.width, qr.y + qr.height), 8.0f, sel, ctx.hovered_id == cid);
            std::string lbl = "+" + std::to_string(kOffsets[i]) + (is_id_ui() ? "h" : "d");
            flyout_draw_text(ctx, lbl, D2D1::RectF(qr.x, qr.y, qr.x + qr.width, qr.y + qr.height), 10.8f, DWRITE_FONT_WEIGHT_SEMI_BOLD, sel ? ctx.pal.accent_text : ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
            int off = kOffsets[i];
            ctrls.push_back({ cid, qr, false, false, [&st, emit_snap, off]() {
                popover_set_countdown_offset_days(st, off);
                st.countdown_editing_title = false;
                emit_snap(popover_build_countdown_snapshot(st));
            }, nullptr, nullptr });
        }
        return 0.0f;
    }

    // 12. kalkulator_konverter
    if (mod_id == "kalkulator_konverter") {
        D2D1_COLOR_F acc = flyout_rgb(0x6366F1);
        popover_draw_header(ctx, tr("Kalkulator", "Calculator"), st.calc_tab == 0 ? tr("Hitung", "Calc") : tr("Konverter", "Converter"), acc);

        float tw = (w - 8.0f) * 0.5f;
        for (int i = 0; i < 2; ++i) {
            RectF tr_r{ x0 + i * (tw + 8.0f), 52.0f, tw, 26.0f };
            std::string cid = "pop_calc_t" + std::to_string(i);
            flyout_draw_tile_bg(ctx, D2D1::RectF(tr_r.x, tr_r.y, tr_r.x + tr_r.width, tr_r.y + tr_r.height), 8.0f, st.calc_tab == i, ctx.hovered_id == cid);
            flyout_draw_text(ctx, i == 0 ? tr("Kalkulator", "Calculator") : tr("Konverter", "Converter"), D2D1::RectF(tr_r.x, tr_r.y, tr_r.x + tr_r.width, tr_r.y + tr_r.height), 11.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, st.calc_tab == i ? ctx.pal.accent_text : ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
            ctrls.push_back({ cid, tr_r, false, false, [&st, i]() { st.calc_tab = i; }, nullptr, nullptr });
        }

        if (st.calc_tab == 0) {
            flyout_draw_card(ctx, D2D1::RectF(x0, 86.0f, x1, 140.0f), 12.0f);
            flyout_draw_text(ctx, st.calc_display, D2D1::RectF(x0 + 12.0f, 92.0f, x1 - 12.0f, 134.0f), 26.0f, DWRITE_FONT_WEIGHT_BOLD, ctx.pal.text, DWRITE_TEXT_ALIGNMENT_TRAILING);

            static const char* kKeys[5][4] = {
                { "C", "BS", "/", "*" },
                { "7", "8", "9", "-" },
                { "4", "5", "6", "+" },
                { "1", "2", "3", "=" },
                { "0", "00", ".", "=" },
            };
            float kw = (w - 18.0f) / 4.0f;
            float kh = 42.0f;
            for (int r = 0; r < 5; ++r) {
                for (int c = 0; c < 4; ++c) {
                    if (r == 4 && c == 3) continue;
                    RectF kr{ x0 + c * (kw + 6.0f), 150.0f + r * (kh + 6.0f), kw, (r == 3 && c == 3) ? (kh * 2.0f + 6.0f) : kh };
                    std::string k = kKeys[r][c];
                    std::string cid = "pop_ck_" + std::to_string(r) + "_" + std::to_string(c);
                    bool is_op = (k == "=" || k == "+" || k == "-" || k == "*" || k == "/");
                    if (k == "=") {
                        popover_draw_accent_btn(ctx, kr, "=", acc, ctx.hovered_id == cid, ctx.pressed_id == cid, 10.0f);
                    } else {
                        flyout_draw_chip(ctx, D2D1::RectF(kr.x, kr.y, kr.x + kr.width, kr.y + kr.height), 10.0f, ctx.hovered_id == cid, ctx.pressed_id == cid);
                        std::string lbl = (k == "BS") ? "\xE2\x8C\xAB"
                            : (k == "*" ? "\xC3\x97"
                            : (k == "/" ? "\xC3\xB7"
                            : (k == "-" ? "\xE2\x88\x92" : k)));
                        flyout_draw_text(ctx, lbl, D2D1::RectF(kr.x, kr.y, kr.x + kr.width, kr.y + kr.height), 15.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, is_op ? acc : ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
                    }
                    ctrls.push_back({ cid, kr, false, false, [&st, emit_snap, k]() {
                        calc_apply_key(st, k);
                        ModuleSnapshot s = make_default_module_snapshot("kalkulator_konverter");
                        s.primary_text = st.calc_display;
                        s.compact_text = st.calc_display;
                        emit_snap(s);
                    }, nullptr, nullptr });
                }
            }
        } else {
            static const char* kConvLabels[3] = { "\xC2\xB0" "C \xE2\x86\x92 \xC2\xB0" "F", "km \xE2\x86\x92 mi", "kg \xE2\x86\x92 lb" };
            float cw = (w - 12.0f) / 3.0f;
            for (int i = 0; i < 3; ++i) {
                RectF cr{ x0 + i * (cw + 6.0f), 90.0f, cw, 28.0f };
                std::string cid = "pop_cv_" + std::to_string(i);
                flyout_draw_tile_bg(ctx, D2D1::RectF(cr.x, cr.y, cr.x + cr.width, cr.y + cr.height), 8.0f, st.conv_mode == i, ctx.hovered_id == cid);
                flyout_draw_text(ctx, kConvLabels[i], D2D1::RectF(cr.x, cr.y, cr.x + cr.width, cr.y + cr.height), 11.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, st.conv_mode == i ? ctx.pal.accent_text : ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
                ctrls.push_back({ cid, cr, false, false, [&st, i]() { st.conv_mode = i; }, nullptr, nullptr });
            }
            double res = (st.conv_mode == 0) ? (st.conv_input * 9.0 / 5.0 + 32.0)
                : (st.conv_mode == 1 ? st.conv_input * 0.621371 : st.conv_input * 2.20462);
            const char* u_in = (st.conv_mode == 0) ? " \xC2\xB0" "C" : (st.conv_mode == 1 ? " km" : " kg");
            const char* u_out = (st.conv_mode == 0) ? " \xC2\xB0" "F" : (st.conv_mode == 1 ? " mi" : " lb");
            flyout_draw_card(ctx, D2D1::RectF(x0, 130.0f, x1, 240.0f), 14.0f);
            flyout_draw_text(ctx, fmt_num(st.conv_input) + u_in, D2D1::RectF(x0, 144.0f, x1, 178.0f), 20.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text_2, DWRITE_TEXT_ALIGNMENT_CENTER);
            flyout_draw_text(ctx, "= " + fmt_num(res) + u_out, D2D1::RectF(x0, 182.0f, x1, 224.0f), 26.0f, DWRITE_FONT_WEIGHT_BOLD, acc, DWRITE_TEXT_ALIGNMENT_CENTER);

            static const double kSteps[4] = { -10.0, -1.0, 1.0, 10.0 };
            static const char* kStepLbl[4] = { "-10", "-1", "+1", "+10" };
            float sw = (w - 18.0f) / 4.0f;
            for (int i = 0; i < 4; ++i) {
                RectF sr{ x0 + i * (sw + 6.0f), 256.0f, sw, 36.0f };
                std::string cid = "pop_cvs_" + std::to_string(i);
                flyout_draw_chip(ctx, D2D1::RectF(sr.x, sr.y, sr.x + sr.width, sr.y + sr.height), 9.0f, ctx.hovered_id == cid, false);
                flyout_draw_text(ctx, kStepLbl[i], D2D1::RectF(sr.x, sr.y, sr.x + sr.width, sr.y + sr.height), 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
                double d = kSteps[i];
                ctrls.push_back({ cid, sr, false, false, [&st, d]() { st.conv_input += d; }, nullptr, nullptr });
            }
        }
        return 0.0f;
    }

    // 13. waktu_layar
    if (mod_id == "waktu_layar") {
        D2D1_COLOR_F acc = flyout_rgb(0x0EA5E9);
        const auto* live = popover_find_live(st, "waktu_layar");
        const std::string total_str = (live && !live->primary_text.empty()) ? live->primary_text : tr("0j 00m", "0h 00m");
        const std::string awake_str = (live && !live->secondary_text.empty()) ? live->secondary_text : tr("Aktif hari ini", "Active today");
        const float ratio = (live && live->progress >= 0.0f) ? std::clamp(live->progress, 0.02f, 1.0f) : 0.08f;
        popover_draw_header(ctx, tr("Waktu Layar", "Screen Time"), total_str, acc);

        D2D1_RECT_F hero = D2D1::RectF(x0, 56.0f, x1, 178.0f);
        flyout_draw_card(ctx, hero, 14.0f);
        flyout_draw_text(ctx, tr("TOTAL AKTIF HARI INI", "TOTAL ACTIVE TODAY"), D2D1::RectF(x0 + 14.0f, 68.0f, x1 - 14.0f, 84.0f), 10.0f, DWRITE_FONT_WEIGHT_BOLD, ctx.pal.text_muted);
        flyout_draw_text(ctx, total_str, D2D1::RectF(x0 + 14.0f, 86.0f, x1 - 14.0f, 126.0f), 30.0f, DWRITE_FONT_WEIGHT_BOLD, acc);
        flyout_draw_text(ctx, awake_str, D2D1::RectF(x0 + 14.0f, 128.0f, x1 - 14.0f, 146.0f), 11.0f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text_2);
        popover_draw_progress_bar(ctx, D2D1::RectF(x0 + 14.0f, 154.0f, x1 - 14.0f, 162.0f), ratio, acc);

        D2D1_RECT_F goal_c = D2D1::RectF(x0, 188.0f, x1, 240.0f);
        flyout_draw_card(ctx, goal_c, 12.0f);
        flyout_draw_text(ctx, tr("Target Harian (8 Jam)", "Daily Limit (8 Hours)"), D2D1::RectF(x0 + 14.0f, 196.0f, x1 - 74.0f, 214.0f), 11.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text);
        flyout_draw_text(ctx, std::to_string(static_cast<int>(std::round(ratio * 100.0f))) + "%", D2D1::RectF(x1 - 70.0f, 196.0f, x1 - 14.0f, 214.0f), 12.0f, DWRITE_FONT_WEIGHT_BOLD, acc, DWRITE_TEXT_ALIGNMENT_TRAILING);
        flyout_draw_text(ctx, tr("Dihitung otomatis dari sesi Windows live", "Tracked automatically from live Windows session"), D2D1::RectF(x0 + 14.0f, 216.0f, x1 - 14.0f, 234.0f), 10.0f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted);
        return 0.0f;
    }

    // 14. jadwal_kelas
    if (mod_id == "jadwal_kelas") {
        D2D1_COLOR_F acc = flyout_rgb(0x14B8A6);
        const auto* live = popover_find_live(st, "jadwal_kelas");
        // Seed local store once if Rust/WebView pushed legacy class items and store is still empty
        if (st.classes.empty() && live && !live->items.empty()) {
            for (const auto& it : live->items) {
                if (it.title.empty()) continue;
                std::string time_part = it.sub;
                std::string room_part;
                size_t sep = it.sub.find('|');
                if (sep != std::string::npos) {
                    time_part = it.sub.substr(0, sep);
                    room_part = it.sub.substr(sep + 1);
                }
                st.classes.push_back({ time_part, it.title, room_part });
            }
        }

        popover_draw_header(
            ctx,
            tr("Jadwal Kelas", "Class Schedule"),
            st.classes.empty() ? tr("Kosong", "Empty") : (std::to_string(st.classes.size()) + tr(" kelas", " classes")),
            acc
        );

        auto commit_and_broadcast = [&st, emit_act, emit_snap]() {
            ModuleSnapshot snap = popover_build_class_schedule_snapshot(st);
            emit_snap(snap);
            emit_act({ "module:jadwal_kelas", "classes_updated", "", "", 0.0, false, 0, 0 });
        };

        float y = 56.0f;
        if (st.classes.empty() && !st.class_adding) {
            flyout_draw_card(ctx, D2D1::RectF(x0, y, x1, y + 106.0f), 14.0f);
            flyout_draw_text(
                ctx,
                tr("Belum ada jadwal kelas", "No class schedule yet"),
                D2D1::RectF(x0 + 14.0f, y + 22.0f, x1 - 14.0f, y + 46.0f),
                13.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER
            );
            flyout_draw_multiline_text(
                ctx,
                tr("Klik tombol di bawah untuk menambahkan mata kuliah, jam, dan ruang kelas.", "Click below to add your subjects, class times, and rooms."),
                D2D1::RectF(x0 + 18.0f, y + 50.0f, x1 - 18.0f, y + 96.0f),
                10.5f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted, DWRITE_TEXT_ALIGNMENT_CENTER
            );
            y += 114.0f;
        } else {
            const size_t max_rows = st.class_adding ? 3u : 4u;
            const size_t max_first = st.classes.size() > max_rows ? st.classes.size() - max_rows : 0u;
            st.class_scroll = std::clamp(st.class_scroll, 0, static_cast<int>(max_first));
            const size_t first_row = static_cast<size_t>(st.class_scroll);
            const size_t last_row = std::min(st.classes.size(), first_row + max_rows);
            for (size_t i = first_row; i < last_row; ++i) {
                const auto& cls = st.classes[i];
                const float card_h = 56.0f;
                flyout_draw_card(ctx, D2D1::RectF(x0, y, x1, y + card_h), 12.0f);
                std::string time_lbl = cls.time.empty() ? tr("Hari ini", "Today") : cls.time;
                if (!cls.room.empty()) time_lbl += " \xC2\xB7 " + cls.room;
                flyout_draw_text(
                    ctx,
                    time_lbl,
                    D2D1::RectF(x0 + 12.0f, y + 8.0f, x1 - 36.0f, y + 24.0f),
                    10.5f, DWRITE_FONT_WEIGHT_BOLD, i == 0 ? acc : ctx.pal.text_muted
                );
                flyout_draw_text(
                    ctx,
                    cls.subject,
                    D2D1::RectF(x0 + 12.0f, y + 26.0f, x1 - 36.0f, y + 46.0f),
                    12.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text
                );

                // Delete class button (×)
                RectF del_r{ x1 - 30.0f, y + (card_h - 22.0f) * 0.5f, 22.0f, 22.0f };
                std::string del_id = "pop_cls_del_" + std::to_string(i);
                bool del_hov = (ctx.hovered_id == del_id);
                if (del_hov) {
                    winrt::com_ptr<ID2D1SolidColorBrush> hb;
                    if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(flyout_rgb(0xEF4444, 0.22f), hb.put()))) {
                        ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(del_r.x, del_r.y, del_r.x + del_r.width, del_r.y + del_r.height), 6.0f, 6.0f), hb.get());
                    }
                }
                flyout_draw_text(
                    ctx, "\xC3\x97",
                    D2D1::RectF(del_r.x, del_r.y - 1.0f, del_r.x + del_r.width, del_r.y + del_r.height),
                    14.0f, DWRITE_FONT_WEIGHT_BOLD, del_hov ? flyout_rgb(0xEF4444) : ctx.pal.text_muted, DWRITE_TEXT_ALIGNMENT_CENTER
                );
                size_t idx_copy = i;
                ctrls.push_back({ del_id, del_r, false, false, [&st, idx_copy, commit_and_broadcast]() {
                    if (idx_copy < st.classes.size()) {
                        st.classes.erase(st.classes.begin() + static_cast<ptrdiff_t>(idx_copy));
                        commit_and_broadcast();
                    }
                }, nullptr, nullptr });

                y += card_h + 8.0f;
            }
            if (st.classes.size() > max_rows) {
                const std::string range = std::to_string(first_row + 1) + "-" + std::to_string(last_row)
                    + " / " + std::to_string(st.classes.size()) + "  \xC2\xB7  " + tr("scroll untuk melihat lainnya", "scroll for more");
                flyout_draw_text(ctx, range, D2D1::RectF(x0, y - 2.0f, x1, y + 12.0f), 9.5f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text_muted, DWRITE_TEXT_ALIGNMENT_CENTER);
                y += 16.0f;
            }
        }

        if (st.class_adding) {
            // Inline 3-field add class form: Subject, Time, Room
            const float form_h = 166.0f;
            flyout_draw_card(ctx, D2D1::RectF(x0, y, x1, y + form_h), 13.0f);

            auto draw_input_field = [&](int field_idx, const char* id, const char* label, const char* placeholder, const std::string& val, float fx, float fy, float fw) {
                flyout_draw_text(ctx, label, D2D1::RectF(fx, fy, fx + fw, fy + 14.0f), 9.5f, DWRITE_FONT_WEIGHT_BOLD, ctx.pal.text_muted);
                RectF br{ fx, fy + 15.0f, fw, 28.0f };
                bool active = (st.class_active_field == field_idx);
                bool hov = (ctx.hovered_id == id);
                D2D1_RECT_F rc = D2D1::RectF(br.x, br.y, br.x + br.width, br.y + br.height);
                winrt::com_ptr<ID2D1SolidColorBrush> bg, bd;
                D2D1_COLOR_F bg_c = ctx.pal.is_light
                    ? D2D1::ColorF(0, 0, 0, active ? 0.06f : (hov ? 0.045f : 0.03f))
                    : D2D1::ColorF(1, 1, 1, active ? 0.11f : (hov ? 0.08f : 0.055f));
                D2D1_COLOR_F bd_c = active ? acc : (ctx.pal.is_light ? D2D1::ColorF(0, 0, 0, 0.12f) : D2D1::ColorF(1, 1, 1, 0.12f));
                if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(bg_c, bg.put()))) {
                    ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(rc, 8.0f, 8.0f), bg.get());
                }
                if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(bd_c, bd.put()))) {
                    ctx.dc->DrawRoundedRectangle(D2D1::RoundedRect(rc, 8.0f, 8.0f), bd.get(), active ? 1.4f : 1.0f);
                }
                std::string shown_txt = val;
                D2D1_COLOR_F txt_col = ctx.pal.text;
                if (shown_txt.empty() && !active) {
                    shown_txt = placeholder;
                    txt_col = ctx.pal.text_muted;
                } else if (active && st.class_caret_visible) {
                    shown_txt += "|";
                }
                flyout_draw_text(
                    ctx, shown_txt,
                    D2D1::RectF(br.x + 8.0f, br.y + 4.0f, br.x + br.width - 8.0f, br.y + br.height - 4.0f),
                    11.5f, DWRITE_FONT_WEIGHT_MEDIUM, txt_col
                );
                ctrls.push_back({ id, br, false, false, [&st, field_idx]() {
                    st.class_active_field = field_idx;
                    st.class_caret_visible = true;
                }, nullptr, nullptr });
            };

            const float fx = x0 + 10.0f;
            const float fw = w - 20.0f;
            draw_input_field(0, "pop_cls_f_subj", tr("MATA KULIAH", "SUBJECT"), tr("cth. Basis Data", "e.g. Databases"), st.class_input_subject, fx, y + 10.0f, fw);
            const float half_w = (fw - 8.0f) * 0.5f;
            draw_input_field(1, "pop_cls_f_time", tr("JAM", "TIME"), tr("cth. 08:00", "e.g. 08:00"), st.class_input_time, fx, y + 60.0f, half_w);
            draw_input_field(2, "pop_cls_f_room", tr("RUANG", "ROOM"), tr("cth. R.302", "e.g. Rm 302"), st.class_input_room, fx + half_w + 8.0f, y + 60.0f, half_w);

            // Cancel + Save buttons
            const float btn_y = y + 122.0f;
            const float btn_w = (fw - 8.0f) * 0.5f;
            RectF cancel_r{ fx, btn_y, btn_w, 32.0f };
            D2D1_RECT_F cancel_rc = D2D1::RectF(cancel_r.x, cancel_r.y, cancel_r.x + cancel_r.width, cancel_r.y + cancel_r.height);
            flyout_draw_row_bg(ctx, cancel_rc, 10.0f, false, ctx.hovered_id == "pop_cls_cancel");
            flyout_draw_text(ctx, tr("Batal", "Cancel"), cancel_rc, 11.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
            ctrls.push_back({ "pop_cls_cancel", cancel_r, false, false, [&st]() {
                st.class_adding = false;
                st.class_input_subject.clear();
                st.class_input_time.clear();
                st.class_input_room.clear();
            }, nullptr, nullptr });

            RectF save_r{ fx + btn_w + 8.0f, btn_y, btn_w, 32.0f };
            popover_draw_accent_btn(ctx, save_r, tr("Simpan", "Save"), acc, ctx.hovered_id == "pop_cls_save", ctx.pressed_id == "pop_cls_save");
            ctrls.push_back({ "pop_cls_save", save_r, false, false, [&st, commit_and_broadcast]() {
                if (popover_commit_class_input(st)) {
                    commit_and_broadcast();
                }
            }, nullptr, nullptr });
        } else {
            RectF add_r{ x0, ctx.height - 46.0f, w, 32.0f };
            popover_draw_accent_btn(ctx, add_r, tr("+ Tambah Jadwal Kelas", "+ Add Class Schedule"), acc, ctx.hovered_id == "pop_cls_add", ctx.pressed_id == "pop_cls_add");
            ctrls.push_back({ "pop_cls_add", add_r, false, false, [&st]() {
                st.class_adding = true;
                st.class_active_field = 0;
                st.class_caret_visible = true;
            }, nullptr, nullptr });
        }
        return 0.0f;
    }

    // 15. text_snippet
    if (mod_id == "text_snippet") {
        D2D1_COLOR_F acc = flyout_rgb(0x6366F1);
        popover_draw_header(ctx, tr("Text Snippet", "Text Snippets"), st.copied_feedback.empty() ? tr("Klik salin", "Click copy") : tr("Tersalin!", "Copied!"), acc);
        float y = 58.0f;
        for (size_t i = 0; i < st.snippets.size(); ++i) {
            const auto& sn = st.snippets[i];
            RectF rr{ x0, y, w, 58.0f };
            std::string cid = "pop_sn_" + std::to_string(i);
            flyout_draw_card(ctx, D2D1::RectF(rr.x, rr.y, rr.x + rr.width, rr.y + rr.height), 11.0f);
            if (ctx.hovered_id == cid) flyout_draw_row_bg(ctx, D2D1::RectF(rr.x, rr.y, rr.x + rr.width, rr.y + rr.height), 11.0f, false, true);
            flyout_draw_text(ctx, sn.title, D2D1::RectF(rr.x + 12.0f, rr.y + 8.0f, rr.x + rr.width - 12.0f, rr.y + 26.0f), 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text);
            flyout_draw_text(ctx, sn.body, D2D1::RectF(rr.x + 12.0f, rr.y + 28.0f, rr.x + rr.width - 12.0f, rr.y + 48.0f), 10.5f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted);
            std::string body = sn.body;
            ctrls.push_back({ cid, rr, false, false, [&st, emit_act, body]() {
                popover_copy_to_clipboard(body);
                st.copied_feedback = "ok";
                emit_act({ "module:text_snippet", "copy_snippet", "", body, 0.0, false, 0, 0 });
            }, nullptr, nullptr });
            y += 66.0f;
        }
        return 0.0f;
    }

    // 16. drop_zone_mini
    if (mod_id == "drop_zone_mini") {
        D2D1_COLOR_F acc = flyout_rgb(0xF59E0B);
        popover_draw_header(ctx, "Drop Zone Mini", std::to_string(st.drop_files.size()) + tr(" berkas", " files"), acc);
        float y = 58.0f;
        if (st.drop_files.empty()) {
            flyout_draw_card(ctx, D2D1::RectF(x0, 58.0f, x1, 126.0f), 12.0f);
            flyout_draw_text(ctx, tr("Rak file sementara kosong.", "File shelf is empty."), D2D1::RectF(x0 + 12.0f, 78.0f, x1 - 12.0f, 106.0f), 12.0f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted, DWRITE_TEXT_ALIGNMENT_CENTER);
        } else {
            for (size_t i = 0; i < st.drop_files.size() && (y + 42.0f <= ctx.height - 54.0f); ++i) {
                RectF rr{ x0, y, w, 42.0f };
                std::string cid = "pop_dz_" + std::to_string(i);
                flyout_draw_card(ctx, D2D1::RectF(rr.x, rr.y, rr.x + rr.width, rr.y + rr.height), 10.0f);
                if (ctx.hovered_id == cid) flyout_draw_row_bg(ctx, D2D1::RectF(rr.x, rr.y, rr.x + rr.width, rr.y + rr.height), 10.0f, false, true);
                flyout_draw_file_icon(ctx, rr.x + 18.0f, rr.y + 21.0f, 15.0f, "doc", acc);
                const std::string& raw = st.drop_files[i];
                size_t slash = raw.find_last_of("\\/");
                std::string display_name = (slash != std::string::npos && slash + 1 < raw.size()) ? raw.substr(slash + 1) : raw;
                flyout_draw_text(ctx, display_name, D2D1::RectF(rr.x + 34.0f, rr.y, rr.x + rr.width - 10.0f, rr.y + rr.height), 11.5f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text);
                std::string fn = raw;
                ctrls.push_back({ cid, rr, false, false, [fn, close_fn]() {
                    popover_copy_to_clipboard(fn);
                    if (fn.find('\\') != std::string::npos || fn.find('/') != std::string::npos) {
                        popover_open_uri(fn);
                        close_fn();
                    }
                }, nullptr, nullptr });
                y += 48.0f;
            }
        }
        RectF shelf_r{ x0, ctx.height - 46.0f, (w - 12.0f) * 0.38f, 32.0f };
        popover_draw_accent_btn(ctx, shelf_r, "Drop Shelf", acc, ctx.hovered_id == "pop_dz_sh", ctx.pressed_id == "pop_dz_sh");
        ctrls.push_back({ "pop_dz_sh", shelf_r, false, false, [emit_act, close_fn]() {
            emit_act({ "module:drop_zone_mini", "open_notch_shelf", "", "", 0.0, false, 0, 0 });
            close_fn();
        }, nullptr, nullptr });

        RectF open_r{ shelf_r.x + shelf_r.width + 6.0f, ctx.height - 46.0f, (w - 12.0f) * 0.34f, 32.0f };
        flyout_draw_chip(ctx, D2D1::RectF(open_r.x, open_r.y, open_r.x + open_r.width, open_r.y + open_r.height), 9.0f, ctx.hovered_id == "pop_dz_ex", false);
        flyout_draw_text(ctx, "Explorer", D2D1::RectF(open_r.x, open_r.y, open_r.x + open_r.width, open_r.y + open_r.height), 11.0f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
        ctrls.push_back({ "pop_dz_ex", open_r, false, false, [close_fn]() { popover_open_uri("explorer.exe"); close_fn(); }, nullptr, nullptr });

        RectF clr_r{ open_r.x + open_r.width + 6.0f, ctx.height - 46.0f, w - shelf_r.width - open_r.width - 12.0f, 32.0f };
        flyout_draw_chip(ctx, D2D1::RectF(clr_r.x, clr_r.y, clr_r.x + clr_r.width, clr_r.y + clr_r.height), 9.0f, ctx.hovered_id == "pop_dz_clr", false);
        flyout_draw_text(ctx, tr("Kosongkan", "Clear"), D2D1::RectF(clr_r.x, clr_r.y, clr_r.x + clr_r.width, clr_r.y + clr_r.height), 11.0f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
        ctrls.push_back({ "pop_dz_clr", clr_r, false, false, [&st, emit_snap, emit_act]() {
            st.drop_files.clear();
            ModuleSnapshot s = make_default_module_snapshot("drop_zone_mini");
            s.primary_text = "Drop Zone";
            s.secondary_text = tr("0 file", "0 files");
            s.compact_text = "0";
            emit_snap(s);
            emit_act({ "module:drop_zone_mini", "clear_shelf", "", "", 0.0, false, 0, 0 });
        }, nullptr, nullptr });
        return 0.0f;
    }

    return 0.0f;
}

} // namespace gili
