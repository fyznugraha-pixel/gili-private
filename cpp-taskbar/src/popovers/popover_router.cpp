#include "popovers/popover_types.h"
#include "core/i18n.h"

#include <Windows.h>
#include <algorithm>
#include <unordered_set>

namespace gili {

namespace {

size_t count_local_fixed_drives() {
    DWORD mask = GetLogicalDrives();
    size_t count = 0;
    for (int i = 0; i < 26 && count < 4; ++i) {
        if ((mask & (1u << i)) == 0) continue;
        wchar_t root[4] = { static_cast<wchar_t>(L'A' + i), L':', L'\\', 0 };
        if (GetDriveTypeW(root) == DRIVE_FIXED) ++count;
    }
    return std::max<size_t>(1, count);
}

} // namespace

void get_catalog_popover_size(const std::string& canonical_id, float& out_w, float& out_h) {
    if (canonical_id == "kalkulator_konverter") { out_w = 320.0f; out_h = 416.0f; return; }
    if (canonical_id == "kuota_ai")             { out_w = 336.0f; out_h = 492.0f; return; }
    if (canonical_id == "mixer_suara")          { out_w = 326.0f; out_h = 368.0f; return; }
    if (canonical_id == "output_audio")         { out_w = 316.0f; out_h = 328.0f; return; }
    if (canonical_id == "suara_ambient" || canonical_id == "to_do_fokus" || canonical_id == "acara_berikutnya") {
        out_w = 314.0f; out_h = 334.0f; return;
    }
    if (canonical_id == "cuaca" || canonical_id == "gpu_suhu") {
        out_w = 316.0f; out_h = 318.0f; return;
    }
    if (canonical_id == "kalender_mini") {
        out_w = 312.0f; out_h = 344.0f; return;
    }
    if (canonical_id == "waktu_sholat" || canonical_id == "check_in_mood") {
        out_w = 306.0f; out_h = 318.0f; return;
    }
    if (canonical_id == "pantau_sistem" || canonical_id == "jaringan") {
        out_w = 316.0f; out_h = 296.0f; return;
    }
    if (canonical_id == "sedang_diputar")       { out_w = 316.0f; out_h = 314.0f; return; }
    if (canonical_id == "hotspot_vpn")          { out_w = 304.0f; out_h = 196.0f; return; }
    if (canonical_id == "kontrol_media")        { out_w = 304.0f; out_h = 220.0f; return; }
    if (canonical_id == "peluncur_cepat")       { out_w = 308.0f; out_h = 236.0f; return; }
    if (canonical_id == "baterai_daya")         { out_w = 306.0f; out_h = 238.0f; return; }
    if (canonical_id == "istirahat_mata")       { out_w = 304.0f; out_h = 248.0f; return; }
    if (canonical_id == "privasi_kamera_mic")   { out_w = 326.0f; out_h = 418.0f; return; }
    if (canonical_id == "tangkap_layar")        { out_w = 306.0f; out_h = 252.0f; return; }
    if (canonical_id == "kualitas_udara")       { out_w = 308.0f; out_h = 262.0f; return; }
    if (canonical_id == "text_snippet")         { out_w = 306.0f; out_h = 266.0f; return; }
    if (canonical_id == "water_tracker")        { out_w = 308.0f; out_h = 276.0f; return; }
    if (canonical_id == "hitung_mundur")        { out_w = 312.0f; out_h = 384.0f; return; }
    if (canonical_id == "mode_fokus")           { out_w = 306.0f; out_h = 278.0f; return; }
    if (canonical_id == "pomodoro")             { out_w = 308.0f; out_h = 282.0f; return; }
    if (canonical_id == "jadwal_kelas")         { out_w = 308.0f; out_h = 284.0f; return; }
    if (canonical_id == "jam_dunia" || canonical_id == "progres_hari" || canonical_id == "waktu_layar") {
        out_w = 308.0f; out_h = 294.0f; return;
    }
    out_w = 306.0f;
    out_h = 296.0f;
}

void get_catalog_popover_size_for_state(
    const std::string& canonical_id,
    const CatalogPopoverState& st,
    float& out_w,
    float& out_h
) {
    get_catalog_popover_size(canonical_id, out_w, out_h);

    if (canonical_id == "kalender_mini") {
        out_w = 312.0f;
        out_h = compute_mini_calendar_popover_height(st);
        return;
    }
    if (canonical_id == "hitung_mundur") {
        out_w = 312.0f;
        out_h = compute_countdown_popover_height(st);
        return;
    }
    if (canonical_id == "acara_berikutnya") {
        out_w = 314.0f;
        if (st.events.empty()) {
            out_h = 208.0f;
        } else {
            const size_t n = std::min<size_t>(st.events.size(), 5);
            out_h = std::max(176.0f, 108.0f + static_cast<float>(n) * 52.0f);
        }
        return;
    }
    if (canonical_id == "to_do_fokus") {
        out_w = 314.0f;
        size_t active_cnt = 0;
        size_t done_cnt = 0;
        for (const auto& t : st.todos) {
            if (t.done) ++done_cnt;
            else ++active_cnt;
        }
        float bh = (active_cnt == 0)
            ? 74.0f
            : static_cast<float>(std::min<size_t>(active_cnt, 5)) * 44.0f;
        if (!st.todo_filter_active_only && done_cnt > 0) {
            bh += 32.0f;
            if (st.todo_show_completed) {
                bh += static_cast<float>(std::min<size_t>(done_cnt, 4)) * 38.0f;
            }
        }
        out_h = std::clamp(70.0f + bh + 54.0f, 174.0f, 436.0f);
        return;
    }
    if (canonical_id == "clipboard") {
        out_w = 306.0f;
        if (st.clipboard_items.empty()) {
            out_h = 208.0f;
        } else {
            const float total_h = static_cast<float>(st.clipboard_items.size()) * 46.0f - 6.0f;
            out_h = 56.0f + std::clamp(total_h, 40.0f, 270.0f) + 56.0f;
        }
        return;
    }
    if (canonical_id == "streak_kebiasaan") {
        out_w = 306.0f;
        const size_t n = std::clamp<size_t>(st.habits.size(), 1, 6);
        out_h = 66.0f + static_cast<float>(n) * 52.0f;
        return;
    }
    if (canonical_id == "jadwal_kelas") {
        out_w = 308.0f;
        const auto* live = popover_find_live(st, "jadwal_kelas");
        const size_t cnt = (live && !live->items.empty()) ? live->items.size() : st.classes.size();
        if (cnt == 0) {
            out_h = 238.0f;
        } else {
            out_h = 110.0f + static_cast<float>(std::min<size_t>(cnt, 3)) * 70.0f;
        }
        return;
    }
    if (canonical_id == "text_snippet") {
        out_w = 306.0f;
        const size_t n = std::clamp<size_t>(st.snippets.size(), 1, 5);
        out_h = 66.0f + static_cast<float>(n) * 66.0f;
        return;
    }
    if (canonical_id == "drop_zone_mini") {
        out_w = 306.0f;
        if (st.drop_files.empty()) {
            out_h = 182.0f;
        } else {
            const size_t n = std::min<size_t>(st.drop_files.size(), 5);
            out_h = 110.0f + static_cast<float>(n) * 48.0f;
        }
        return;
    }
    if (canonical_id == "output_audio") {
        out_w = 316.0f;
        if (st.audio_endpoints.empty()) {
            out_h = 216.0f;
        } else {
            const size_t n = std::min<size_t>(st.audio_endpoints.size(), 3);
            out_h = 151.0f + static_cast<float>(n) * 43.0f;
        }
        return;
    }
    if (canonical_id == "desktop_virtual") {
        out_w = 306.0f;
        int total = st.total_desktops;
        if (const auto* live = popover_find_live(st, "desktop_virtual"); live && live->total_count > 0) {
            total = live->total_count;
        }
        const int rows = (std::clamp(total, 1, 4) + 1) / 2;
        out_h = 106.0f + static_cast<float>(rows) * 62.0f;
        return;
    }
    if (canonical_id == "penyimpanan") {
        out_w = 306.0f;
        const size_t n = st.drives.empty()
            ? count_local_fixed_drives()
            : std::clamp<size_t>(st.drives.size(), 1, 4);
        out_h = 108.0f + static_cast<float>(n) * 62.0f;
        return;
    }
    if (canonical_id == "privasi_kamera_mic") {
        out_w = 326.0f;
        if (st.input_endpoints.empty()) {
            out_h = 352.0f;
        } else {
            const float total_h = static_cast<float>(st.input_endpoints.size()) * 42.0f - 4.0f;
            out_h = 244.0f + std::clamp(total_h, 38.0f, 164.0f) + 56.0f;
        }
        return;
    }
    if (canonical_id == "mixer_suara") {
        out_w = 326.0f;
        if (st.audio_sessions.empty()) {
            out_h = 262.0f;
        } else {
            const float total_h = static_cast<float>(st.audio_sessions.size()) * 47.0f - 5.0f;
            out_h = 142.0f + std::clamp(total_h, 42.0f, 230.0f) + 56.0f;
        }
        return;
    }
    if (canonical_id == "baterai_perangkat") {
        out_w = 306.0f;
        const auto* live = popover_find_live(st, "baterai_perangkat");
        const size_t dev_cnt = (live && !live->bars.empty()) ? live->bars.size() : 0;
        if (dev_cnt == 0) {
            out_h = 274.0f;
        } else {
            const size_t n = std::min<size_t>(dev_cnt, 3);
            out_h = 108.0f + static_cast<float>(n) * 62.0f;
        }
        return;
    }
    if (canonical_id == "suara_ambient") {
        out_w = 314.0f;
        const size_t n = std::clamp<size_t>(st.ambient_tracks.size(), 1, 6);
        out_h = 68.0f + static_cast<float>(n) * 58.0f;
        return;
    }
    if (canonical_id == "kuota_ai") {
        out_w = 336.0f;
        const size_t n = std::clamp<size_t>(st.ai_quota_providers.size(), 1, 4);
        out_h = 116.0f + static_cast<float>(n) * 126.0f;
        return;
    }
}

float draw_catalog_module_popover(
    const std::string& raw_module_id,
    FlyoutDrawCtx& ctx,
    CatalogPopoverState& st,
    std::vector<FlyoutHitControl>& ctrls,
    const PopoverActionFn& emit_act,
    const PopoverSnapshotEmitFn& emit_snap,
    const PopoverCloseFn& close_fn
) {
    const std::string cid = canonicalize_catalog_module_id(raw_module_id);

    static const std::unordered_set<std::string> kB1 = {
        "acara_berikutnya", "to_do_fokus", "pomodoro", "catat_cepat",
        "clipboard", "water_tracker", "kalender_mini", "streak_kebiasaan"
    };
    static const std::unordered_set<std::string> kB2 = {
        "tangkap_layar", "peluncur_cepat", "hitung_mundur", "kalkulator_konverter",
        "waktu_layar", "jadwal_kelas", "text_snippet", "drop_zone_mini"
    };
    static const std::unordered_set<std::string> kB3 = {
        "pantau_sistem", "jaringan", "baterai_daya", "output_audio",
        "desktop_virtual", "mode_fokus", "gpu_suhu", "penyimpanan"
    };
    static const std::unordered_set<std::string> kB4 = {
        "privasi_kamera_mic", "mixer_suara", "baterai_perangkat", "hotspot_vpn",
        "sedang_diputar", "cuaca", "jam_dunia", "visualizer"
    };

    float max_scroll = 0.0f;
    if (kB1.count(cid)) max_scroll = draw_popover_batch_1(cid, ctx, st, ctrls, emit_act, emit_snap, close_fn);
    else if (kB2.count(cid)) max_scroll = draw_popover_batch_2(cid, ctx, st, ctrls, emit_act, emit_snap, close_fn);
    else if (kB3.count(cid)) max_scroll = draw_popover_batch_3(cid, ctx, st, ctrls, emit_act, emit_snap, close_fn);
    else if (kB4.count(cid)) max_scroll = draw_popover_batch_4(cid, ctx, st, ctrls, emit_act, emit_snap, close_fn);
    else max_scroll = draw_popover_batch_5(cid, ctx, st, ctrls, emit_act, emit_snap, close_fn);

    popover_draw_view_switcher(cid, ctx, st, ctrls, emit_act);
    return max_scroll;
}

bool has_active_popover_timers(const CatalogPopoverState& st) {
    return st.pomo_running || st.focus_running || st.eye_running;
}

bool tick_catalog_popover_timers(
    CatalogPopoverState& st,
    const PopoverSnapshotEmitFn& emit_snap,
    bool /*piped_mode*/,
    const PopoverActionFn& emit_act
) {
    bool changed = false;
    if (st.pomo_running) {
        const int pomo_secs[3] = {
            std::max(60, st.pomo_focus_sec),
            std::max(60, st.pomo_short_sec),
            std::max(60, st.pomo_long_sec),
        };
        if (st.pomo_seconds_left > 0) {
            --st.pomo_seconds_left;
        } else {
            st.pomo_running = false;
            if (st.pomo_mode == 0) ++st.pomo_sessions_done;
            if (emit_act) emit_act({ "module:pomodoro", "play_sound", "pomodoro", "", 0.0, false, 0, 0 });
        }
        int tot = pomo_secs[std::clamp(st.pomo_mode, 0, 2)];
        ModuleSnapshot s = make_default_module_snapshot("pomodoro");
        s.primary_text = popover_format_mmss(st.pomo_seconds_left);
        s.compact_text = s.primary_text;
        s.progress = std::clamp(static_cast<float>(st.pomo_seconds_left) / static_cast<float>(tot), 0.02f, 1.0f);
        s.active = st.pomo_running;
        emit_snap(s);
        changed = true;
    }
    if (st.focus_running) {
        if (st.focus_seconds_left > 0) --st.focus_seconds_left;
        else {
            st.focus_running = false;
            if (emit_act) emit_act({ "module:sesi_fokus", "play_sound", "pomodoro", "", 0.0, false, 0, 0 });
        }
        changed = true;
    }
    if (st.eye_running) {
        if (st.eye_seconds_left > 0) {
            --st.eye_seconds_left;
        } else {
            st.eye_on_break = !st.eye_on_break;
            st.eye_seconds_left = st.eye_on_break ? 20 : (20 * 60);
            if (emit_act) emit_act({ "module:istirahat_mata", "play_sound", "reminder", "", 0.0, false, 0, 0 });
        }
        float tot = st.eye_on_break ? 20.0f : 1200.0f;
        ModuleSnapshot s = make_default_module_snapshot("istirahat_mata");
        s.primary_text = st.eye_on_break
            ? (std::to_string(st.eye_seconds_left) + tr(" dtk", " sec"))
            : (std::to_string(std::max(1, (st.eye_seconds_left + 59) / 60)) + tr("m lagi", "m left"));
        s.compact_text = st.eye_on_break
            ? (std::to_string(st.eye_seconds_left) + "s")
            : (std::to_string(std::max(1, (st.eye_seconds_left + 59) / 60)) + "m");
        s.progress = std::clamp(static_cast<float>(st.eye_seconds_left) / tot, 0.04f, 1.0f);
        s.active = st.eye_running;
        emit_snap(s);
        changed = true;
    }
    return changed;
}

} // namespace gili
