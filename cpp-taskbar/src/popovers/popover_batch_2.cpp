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

    // 11. hitung_mundur
    if (mod_id == "hitung_mundur") {
        D2D1_COLOR_F acc = flyout_rgb(0xA855F7);
        popover_draw_header(ctx, tr("Hitung Mundur", "Countdown"), st.countdown_running ? tr("Aktif", "Active") : tr("Siap", "Ready"), acc);
        static const int kMins[4] = { 5, 15, 30, 60 };
        float pw = (w - 18.0f) / 4.0f;
        for (int i = 0; i < 4; ++i) {
            RectF pr{ x0 + i * (pw + 6.0f), 56.0f, pw, 28.0f };
            std::string cid = "pop_cd_p" + std::to_string(i);
            bool sel = (st.countdown_preset_min == kMins[i]);
            flyout_draw_tile_bg(ctx, D2D1::RectF(pr.x, pr.y, pr.x + pr.width, pr.y + pr.height), 8.0f, sel, ctx.hovered_id == cid);
            flyout_draw_text(ctx, std::to_string(kMins[i]) + "m", D2D1::RectF(pr.x, pr.y, pr.x + pr.width, pr.y + pr.height), 11.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, sel ? ctx.pal.accent_text : ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
            int m = kMins[i];
            ctrls.push_back({ cid, pr, false, false, [&st, emit_snap, m]() {
                st.countdown_preset_min = m;
                st.countdown_seconds_left = m * 60;
                st.countdown_running = false;
                ModuleSnapshot s = make_default_module_snapshot("hitung_mundur");
                s.primary_text = popover_format_mmss(st.countdown_seconds_left);
                s.compact_text = s.primary_text;
                s.progress = 1.0f;
                s.active = false;
                emit_snap(s);
            }, nullptr, nullptr });
        }

        flyout_draw_card(ctx, D2D1::RectF(x0, 96.0f, x1, 206.0f), 16.0f);
        flyout_draw_text(ctx, popover_format_mmss(st.countdown_seconds_left), D2D1::RectF(x0, 110.0f, x1, 168.0f), 40.0f, DWRITE_FONT_WEIGHT_BOLD, ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
        float prog = 1.0f - static_cast<float>(st.countdown_seconds_left) / static_cast<float>(std::max(1, st.countdown_preset_min * 60));
        popover_draw_progress_bar(ctx, D2D1::RectF(x0 + 18.0f, 178.0f, x1 - 18.0f, 186.0f), prog, acc);

        RectF go_r{ x0, 222.0f, (w - 8.0f) * 0.62f, 36.0f };
        popover_draw_accent_btn(ctx, go_r, st.countdown_running ? tr("Jeda", "Pause") : tr("Mulai", "Start"), acc, ctx.hovered_id == "pop_cd_go", ctx.pressed_id == "pop_cd_go");
        ctrls.push_back({ "pop_cd_go", go_r, false, false, [&st, emit_snap]() {
            st.countdown_running = !st.countdown_running;
            ModuleSnapshot s = make_default_module_snapshot("hitung_mundur");
            s.primary_text = popover_format_mmss(st.countdown_seconds_left);
            s.compact_text = s.primary_text;
            s.progress = std::clamp(static_cast<float>(st.countdown_seconds_left) / static_cast<float>(std::max(1, st.countdown_preset_min * 60)), 0.02f, 1.0f);
            s.active = st.countdown_running;
            emit_snap(s);
        }, nullptr, nullptr });

        RectF rst_r{ go_r.x + go_r.width + 8.0f, 222.0f, w - go_r.width - 8.0f, 36.0f };
        flyout_draw_chip(ctx, D2D1::RectF(rst_r.x, rst_r.y, rst_r.x + rst_r.width, rst_r.y + rst_r.height), 10.0f, ctx.hovered_id == "pop_cd_rst", false);
        flyout_draw_text(ctx, "Reset", D2D1::RectF(rst_r.x, rst_r.y, rst_r.x + rst_r.width, rst_r.y + rst_r.height), 11.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
        ctrls.push_back({ "pop_cd_rst", rst_r, false, false, [&st, emit_snap]() {
            st.countdown_running = false;
            st.countdown_seconds_left = st.countdown_preset_min * 60;
            ModuleSnapshot s = make_default_module_snapshot("hitung_mundur");
            s.primary_text = popover_format_mmss(st.countdown_seconds_left);
            s.compact_text = s.primary_text;
            s.progress = 1.0f;
            s.active = false;
            emit_snap(s);
        }, nullptr, nullptr });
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
        std::vector<PopoverClassItem> shown;
        if (live && !live->items.empty()) {
            for (const auto& it : live->items) {
                std::string time_part = it.sub;
                std::string room_part;
                size_t sep = it.sub.find('|');
                if (sep != std::string::npos) {
                    time_part = it.sub.substr(0, sep);
                    room_part = it.sub.substr(sep + 1);
                }
                shown.push_back({ time_part, it.title, room_part });
            }
        } else {
            shown = st.classes;
        }
        popover_draw_header(ctx, tr("Jadwal Kelas", "Class Schedule"), shown.empty() ? tr("Kosong", "Empty") : (std::to_string(shown.size()) + tr(" kelas", " classes")), acc);
        if (shown.empty()) {
            flyout_draw_card(ctx, D2D1::RectF(x0, 58.0f, x1, 212.0f), 14.0f);
            flyout_draw_text(ctx, tr("Belum ada jadwal kelas", "No class schedule yet"), D2D1::RectF(x0 + 14.0f, 102.0f, x1 - 14.0f, 126.0f), 13.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
            flyout_draw_multiline_text(ctx, tr("Tambahkan jadwal kelas di Pengaturan Taskbar agar tampil otomatis di sini.", "Add your class schedule in Taskbar Settings to see upcoming classes here."), D2D1::RectF(x0 + 18.0f, 130.0f, x1 - 18.0f, 184.0f), 10.5f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted, DWRITE_TEXT_ALIGNMENT_CENTER);
        } else {
            float y = 58.0f;
            for (size_t i = 0; i < shown.size() && i < 3; ++i) {
                flyout_draw_card(ctx, D2D1::RectF(x0, y, x1, y + 64.0f), 12.0f);
                flyout_draw_text(ctx, shown[i].time.empty() ? tr("Hari ini", "Today") : shown[i].time, D2D1::RectF(x0 + 12.0f, y + 8.0f, x1 - 12.0f, y + 24.0f), 10.5f, DWRITE_FONT_WEIGHT_BOLD, i == 0 ? acc : ctx.pal.text_muted);
                flyout_draw_text(ctx, shown[i].subject, D2D1::RectF(x0 + 12.0f, y + 24.0f, x1 - 12.0f, y + 42.0f), 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text);
                flyout_draw_text(ctx, shown[i].room, D2D1::RectF(x0 + 12.0f, y + 42.0f, x1 - 12.0f, y + 58.0f), 10.5f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted);
                y += 70.0f;
            }
        }
        RectF cfg_r{ x0, ctx.height - 46.0f, w, 32.0f };
        popover_draw_accent_btn(ctx, cfg_r, tr("Atur Jadwal Kelas", "Manage Class Schedule"), acc, ctx.hovered_id == "pop_cls_cfg", ctx.pressed_id == "pop_cls_cfg");
        ctrls.push_back({ "pop_cls_cfg", cfg_r, false, false, [emit_act, close_fn]() {
            emit_act({ "module:jadwal_kelas", "open_settings", "", "", 0.0, false, 0, 0 });
            close_fn();
        }, nullptr, nullptr });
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
            flyout_draw_text(ctx, tr("Rak file sementara kosong.", "File shelf is empty."), D2D1::RectF(x0, 120.0f, x1, 150.0f), 12.0f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted, DWRITE_TEXT_ALIGNMENT_CENTER);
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
