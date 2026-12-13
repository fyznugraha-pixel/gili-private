#include "popovers/popover_types.h"
#include "core/i18n.h"

#include <Windows.h>
#include <algorithm>
#include <cstdio>

namespace gili {

namespace {

int days_in_month_greg(int y, int m) {
    static const int kDays[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    if (m == 2 && ((y % 4 == 0 && y % 100 != 0) || (y % 400 == 0))) return 29;
    return kDays[std::clamp(m - 1, 0, 11)];
}

int dow_greg(int y, int m, int d) {
    if (m < 3) { m += 12; --y; }
    int k = y % 100;
    int j = y / 100;
    int h = (d + (13 * (m + 1)) / 5 + k + k / 4 + j / 4 + 5 * j) % 7;
    return (h + 6) % 7; // 0=Sun..6=Sat
}

constexpr int kMiniCalPageSize = 3;
constexpr float kMiniCalItemH = 29.0f;
constexpr float kMiniCalItemGap = 5.0f;
constexpr float kMiniCalItemStride = kMiniCalItemH + kMiniCalItemGap;

void resolve_mini_cal_ym(const CatalogPopoverState& st, int& out_y, int& out_m) {
    if (st.mini_cal_year >= 1970 && st.mini_cal_month >= 1 && st.mini_cal_month <= 12) {
        out_y = st.mini_cal_year;
        out_m = st.mini_cal_month;
        return;
    }
    SYSTEMTIME now{};
    GetLocalTime(&now);
    out_y = now.wYear;
    out_m = now.wMonth;
}

int count_mini_cal_visible_items(const CatalogPopoverState& st, int y, int m, bool& out_matches) {
    out_matches = st.mini_cal_loaded && st.mini_cal_loaded_year == y && st.mini_cal_loaded_month == m;
    if (!out_matches) return 0;
    int cnt = 0;
    for (const auto& e : st.mini_cal_entries) {
        if (st.mini_cal_selected_day > 0 && e.day != st.mini_cal_selected_day) continue;
        ++cnt;
    }
    return cnt;
}

} // namespace

int mini_calendar_total_pages(const CatalogPopoverState& st) {
    int y = 0, m = 0;
    resolve_mini_cal_ym(st, y, m);
    bool matches = false;
    int cnt = count_mini_cal_visible_items(st, y, m, matches);
    if (!matches || cnt <= 0) return 1;
    return std::max(1, (cnt + kMiniCalPageSize - 1) / kMiniCalPageSize);
}

float compute_mini_calendar_popover_height(const CatalogPopoverState& st) {
    int y = 0, m = 0;
    resolve_mini_cal_ym(st, y, m);
    int first_dow = dow_greg(y, m, 1);
    int dim = days_in_month_greg(y, m);
    int num_rows = (first_dow + dim + 6) / 7;
    const float list_top = 98.0f + static_cast<float>(num_rows) * 25.0f + 6.0f + 7.0f + 24.0f;

    bool matches = false;
    int cnt = count_mini_cal_visible_items(st, y, m, matches);
    if (!matches || cnt == 0) {
        return list_top + 32.0f + 14.0f;
    }
    int total_pages = std::max(1, (cnt + kMiniCalPageSize - 1) / kMiniCalPageSize);
    int rows_shown = (total_pages > 1) ? kMiniCalPageSize : cnt;
    float h = list_top + static_cast<float>(rows_shown) * kMiniCalItemStride - kMiniCalItemGap;
    if (total_pages > 1) {
        h += 8.0f + 24.0f;
    }
    return h + 14.0f;
}

float draw_popover_batch_1(
    const std::string& mod_id,
    FlyoutDrawCtx& ctx,
    CatalogPopoverState& st,
    std::vector<FlyoutHitControl>& ctrls,
    const PopoverActionFn& emit_act,
    const PopoverSnapshotEmitFn& emit_snap,
    const PopoverCloseFn&
) {
    const float x0 = 16.0f;
    const float x1 = ctx.width - 16.0f;
    const float w = x1 - x0;

    // 1. acara_berikutnya
    if (mod_id == "acara_berikutnya") {
        D2D1_COLOR_F acc = flyout_rgb(0x3B82F6);
        int rem = 0;
        for (const auto& e : st.events) if (!e.done) ++rem;
        popover_draw_header(ctx, tr("Acara Berikutnya", "Upcoming Events"), std::to_string(rem) + tr(" agenda", " events"), acc);

        float y = 56.0f;
        const float ev_limit = ctx.height - 54.0f;
        if (st.events.empty()) {
            flyout_draw_card(ctx, D2D1::RectF(x0, 62.0f, x1, 178.0f), 14.0f);
            flyout_draw_text(ctx, tr("Belum ada agenda hari ini", "No events today"), D2D1::RectF(x0 + 14.0f, 92.0f, x1 - 14.0f, 118.0f), 12.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
            flyout_draw_text(ctx, tr("Klik tombol di bawah untuk menambah agenda cepat.", "Click below to add a quick event."), D2D1::RectF(x0 + 14.0f, 120.0f, x1 - 14.0f, 146.0f), 10.5f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted, DWRITE_TEXT_ALIGNMENT_CENTER);
        } else {
            // Render active events first, then completed events cleanly below
            std::vector<size_t> ordered;
            for (size_t i = 0; i < st.events.size(); ++i) if (!st.events[i].done) ordered.push_back(i);
            for (size_t i = 0; i < st.events.size(); ++i) if (st.events[i].done) ordered.push_back(i);

            for (size_t idx : ordered) {
                if (y + 46.0f > ev_limit) break;
                auto& ev = st.events[idx];
                RectF rr{ x0, y, w, 46.0f };
                std::string cid = "pop_ev_" + std::to_string(idx);
                flyout_draw_card(ctx, D2D1::RectF(rr.x, rr.y, rr.x + rr.width, rr.y + rr.height), 11.0f);
                if (ctx.hovered_id == cid) {
                    flyout_draw_row_bg(ctx, D2D1::RectF(rr.x, rr.y, rr.x + rr.width, rr.y + rr.height), 11.0f, false, true);
                }
                flyout_draw_text(ctx, ev.time_str, D2D1::RectF(rr.x + 10.0f, rr.y + 6.0f, rr.x + 60.0f, rr.y + 40.0f), 11.5f, DWRITE_FONT_WEIGHT_BOLD, ev.done ? ctx.pal.text_muted : acc);
                flyout_draw_text(ctx, ev.title, D2D1::RectF(rr.x + 62.0f, rr.y + 6.0f, rr.x + rr.width - 28.0f, rr.y + 24.0f), 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ev.done ? ctx.pal.text_muted : ctx.pal.text);
                flyout_draw_text(ctx, ev.done ? tr("Selesai", "Done") : ev.location, D2D1::RectF(rr.x + 62.0f, rr.y + 24.0f, rr.x + rr.width - 28.0f, rr.y + 40.0f), 10.0f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted);
                flyout_draw_radio(ctx, rr.x + rr.width - 16.0f, rr.y + 23.0f, ev.done);

                ctrls.push_back({ cid, rr, false, false, [&st, emit_snap, emit_act, idx]() {
                    if (idx < st.events.size()) {
                        st.events[idx].done = !st.events[idx].done;
                        ModuleSnapshot s = make_default_module_snapshot("acara_berikutnya");
                        bool found_next = false;
                        for (const auto& e : st.events) {
                            if (!e.done) { s.primary_text = e.title; s.secondary_text = e.time_str; s.compact_text = e.time_str; found_next = true; break; }
                        }
                        if (!found_next) { s.primary_text = tr("Tidak ada acara", "No events"); s.secondary_text = tr("Semua selesai", "All done"); }
                        emit_snap(s);
                        emit_act({ "module:acara_berikutnya", "toggle_event", std::to_string(idx), "", 0.0, st.events[idx].done, 0, 0 });
                    }
                }, nullptr, nullptr });
                y += 52.0f;
            }
        }
        RectF add_r{ x0, ctx.height - 46.0f, w, 32.0f };
        popover_draw_accent_btn(ctx, add_r, tr("+ Tambah Agenda Cepat", "+ Add Quick Event"), acc, ctx.hovered_id == "pop_ev_add", ctx.pressed_id == "pop_ev_add");
        ctrls.push_back({ "pop_ev_add", add_r, false, false, [&st, emit_snap, emit_act]() {
            SYSTEMTIME now{};
            GetLocalTime(&now);
            char tbuf[16]{};
            std::snprintf(tbuf, sizeof(tbuf), "%02d:00", (now.wHour + 1) % 24);
            std::string title = std::string(tr("Sesi Fokus #", "Focus Session #")) + std::to_string(st.events.size() + 1);
            st.events.push_back({ tbuf, title, tr("Jadwal", "Schedule"), false });
            ModuleSnapshot s = make_default_module_snapshot("acara_berikutnya");
            for (const auto& e : st.events) {
                if (!e.done) { s.primary_text = e.title; s.secondary_text = e.time_str; s.compact_text = e.time_str; break; }
            }
            emit_snap(s);
            emit_act({ "module:acara_berikutnya", "add_event", "", title, 0.0, false, 0, 0 });
        }, nullptr, nullptr });
        return 0.0f;
    }

    // 2. to_do_fokus — Active tasks on top, completed tasks automatically move into collapsible "Selesai" cluster!
    if (mod_id == "to_do_fokus") {
        D2D1_COLOR_F acc = flyout_rgb(0x10B981);
        std::vector<size_t> active_idxs, done_idxs;
        for (size_t i = 0; i < st.todos.size(); ++i) {
            if (st.todos[i].done) done_idxs.push_back(i);
            else active_idxs.push_back(i);
        }
        const int done_cnt = static_cast<int>(done_idxs.size());
        popover_draw_header(ctx, tr("To-Do Fokus", "Focus To-Do"), std::to_string(done_cnt) + "/" + std::to_string(st.todos.size()), acc);

        float ratio = st.todos.empty() ? 1.0f : static_cast<float>(done_cnt) / static_cast<float>(st.todos.size());
        popover_draw_progress_bar(ctx, D2D1::RectF(x0, 54.0f, x1, 60.0f), ratio, acc);

        auto emit_todo_snap = [&st, emit_snap]() {
            int dn = 0;
            std::string next_title;
            for (const auto& item : st.todos) {
                if (item.done) ++dn;
                else if (next_title.empty()) next_title = item.text;
            }
            int pending = std::max(0, static_cast<int>(st.todos.size()) - dn);
            ModuleSnapshot s = make_default_module_snapshot("to_do_fokus");
            s.primary_text = (pending > 0 && !next_title.empty()) ? next_title : tr("Semua selesai", "All done");
            s.secondary_text = (pending > 0) ? (std::to_string(pending) + tr(" tugas tersisa", " tasks left")) : tr("Tidak ada tugas", "No tasks");
            s.compact_text = std::to_string(pending);
            s.badge_text = (pending > 0) ? std::to_string(pending) : "";
            s.progress = st.todos.empty() ? 1.0f : static_cast<float>(dn) / static_cast<float>(st.todos.size());
            s.active = (pending == 0 && !st.todos.empty());
            emit_snap(s);
        };

        float y = 70.0f;
        const float bottom_limit = ctx.height - 54.0f;
        const float reserve_cluster = (!st.todo_filter_active_only && !done_idxs.empty()) ? 34.0f : 0.0f;

        if (active_idxs.empty()) {
            flyout_draw_card(ctx, D2D1::RectF(x0, y, x1, y + 66.0f), 12.0f);
            flyout_draw_text(ctx, st.todos.empty() ? tr("Belum ada tugas", "No tasks yet") : tr("Semua tugas selesai!", "All tasks complete!"), D2D1::RectF(x0 + 12.0f, y + 12.0f, x1 - 12.0f, y + 34.0f), 13.0f, DWRITE_FONT_WEIGHT_BOLD, acc, DWRITE_TEXT_ALIGNMENT_CENTER);
            flyout_draw_text(ctx, st.todos.empty() ? tr("Tambahkan tugas fokus baru di bawah", "Add a new focus task below") : tr("Semua item sudah dipindahkan ke Selesai", "All items moved to Completed"), D2D1::RectF(x0 + 12.0f, y + 36.0f, x1 - 12.0f, y + 54.0f), 10.5f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted, DWRITE_TEXT_ALIGNMENT_CENTER);
            y += 74.0f;
        } else {
            for (size_t idx : active_idxs) {
                if (y + 38.0f > bottom_limit - reserve_cluster) break;
                const auto& t = st.todos[idx];
                RectF rr{ x0, y, w, 38.0f };
                std::string cid = "pop_todo_" + std::to_string(idx);
                flyout_draw_card(ctx, D2D1::RectF(rr.x, rr.y, rr.x + rr.width, rr.y + rr.height), 10.0f);
                if (ctx.hovered_id == cid) {
                    flyout_draw_row_bg(ctx, D2D1::RectF(rr.x, rr.y, rr.x + rr.width, rr.y + rr.height), 10.0f, false, true);
                }
                flyout_draw_radio(ctx, rr.x + 16.0f, rr.y + 19.0f, false);
                flyout_draw_text(ctx, t.text, D2D1::RectF(rr.x + 32.0f, rr.y, rr.x + rr.width - 10.0f, rr.y + rr.height), 11.5f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text);
                ctrls.push_back({ cid, rr, false, false, [&st, emit_todo_snap, emit_act, idx]() {
                    if (idx < st.todos.size()) {
                        st.todos[idx].done = true;
                        emit_todo_snap();
                        emit_act({ "module:to_do_fokus", "toggle_todo", st.todos[idx].id, "", 0.0, true, 0, 0 });
                    }
                }, nullptr, nullptr });
                y += 44.0f;
            }
        }

        // Collapsible "Selesai (N)" cluster for completed todos!
        if (!st.todo_filter_active_only && !done_idxs.empty() && (y + 28.0f <= bottom_limit)) {
            RectF cl_hdr{ x0, y, w, 26.0f };
            std::string cl_lbl = std::string(st.todo_show_completed ? tr("Sembunyikan Selesai (", "Hide Completed (") : tr("Selesai (", "Completed (")) + std::to_string(done_idxs.size()) + ")";
            flyout_draw_chip(ctx, D2D1::RectF(cl_hdr.x, cl_hdr.y, cl_hdr.x + cl_hdr.width, cl_hdr.y + cl_hdr.height), 8.0f, ctx.hovered_id == "pop_todo_cl", false);
            flyout_draw_text(ctx, cl_lbl, D2D1::RectF(cl_hdr.x + 10.0f, cl_hdr.y, cl_hdr.x + cl_hdr.width - 28.0f, cl_hdr.y + cl_hdr.height), 10.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, acc);
            if (st.todo_show_completed) flyout_draw_chevron_up(ctx, cl_hdr.x + cl_hdr.width - 14.0f, cl_hdr.y + 13.0f, 8.0f, ctx.pal.text_muted);
            else flyout_draw_chevron_right(ctx, cl_hdr.x + cl_hdr.width - 14.0f, cl_hdr.y + 13.0f, 8.0f, ctx.pal.text_muted);
            ctrls.push_back({ "pop_todo_cl", cl_hdr, false, false, [&st]() { st.todo_show_completed = !st.todo_show_completed; }, nullptr, nullptr });
            y += 32.0f;

            if (st.todo_show_completed) {
                for (size_t idx : done_idxs) {
                    if (y + 34.0f > bottom_limit) break;
                    const auto& t = st.todos[idx];
                    RectF rr{ x0, y, w, 34.0f };
                    std::string cid = "pop_todo_dn_" + std::to_string(idx);
                    flyout_draw_card(ctx, D2D1::RectF(rr.x, rr.y, rr.x + rr.width, rr.y + rr.height), 9.0f);
                    if (ctx.hovered_id == cid) flyout_draw_row_bg(ctx, D2D1::RectF(rr.x, rr.y, rr.x + rr.width, rr.y + rr.height), 9.0f, false, true);
                    winrt::com_ptr<ID2D1SolidColorBrush> gbr;
                    if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(acc, gbr.put())) && gbr) {
                        ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(rr.x + 15.0f, rr.y + 17.0f), 6.5f, 6.5f), gbr.get());
                    }
                    flyout_draw_text(ctx, "\xE2\x9C\x93", D2D1::RectF(rr.x + 8.0f, rr.y + 8.0f, rr.x + 22.0f, rr.y + 26.0f), 9.5f, DWRITE_FONT_WEIGHT_BOLD, D2D1::ColorF(1, 1, 1, 0.98f), DWRITE_TEXT_ALIGNMENT_CENTER);
                    flyout_draw_text(ctx, t.text, D2D1::RectF(rr.x + 30.0f, rr.y, rr.x + rr.width - 10.0f, rr.y + rr.height), 11.0f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted);
                    ctrls.push_back({ cid, rr, false, false, [&st, emit_todo_snap, emit_act, idx]() {
                        if (idx < st.todos.size()) {
                            st.todos[idx].done = false;
                            emit_todo_snap();
                            emit_act({ "module:to_do_fokus", "toggle_todo", st.todos[idx].id, "", 0.0, false, 0, 0 });
                        }
                    }, nullptr, nullptr });
                    y += 38.0f;
                }
            }
        }

        RectF flt_r{ x0, ctx.height - 46.0f, (w - 8.0f) * 0.45f, 32.0f };
        flyout_draw_chip(ctx, D2D1::RectF(flt_r.x, flt_r.y, flt_r.x + flt_r.width, flt_r.y + flt_r.height), 9.0f, ctx.hovered_id == "pop_todo_flt", false);
        flyout_draw_text(ctx, st.todo_filter_active_only ? tr("Semua", "All") : tr("Aktif saja", "Active only"), D2D1::RectF(flt_r.x, flt_r.y, flt_r.x + flt_r.width, flt_r.y + flt_r.height), 11.0f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
        ctrls.push_back({ "pop_todo_flt", flt_r, false, false, [&st]() { st.todo_filter_active_only = !st.todo_filter_active_only; }, nullptr, nullptr });

        RectF add_r{ flt_r.x + flt_r.width + 8.0f, ctx.height - 46.0f, w - flt_r.width - 8.0f, 32.0f };
        popover_draw_accent_btn(ctx, add_r, tr("+ Tugas Baru", "+ New Task"), acc, ctx.hovered_id == "pop_todo_add", ctx.pressed_id == "pop_todo_add");
        ctrls.push_back({ "pop_todo_add", add_r, false, false, [&st, emit_todo_snap, emit_act]() {
            int max_id = 0;
            for (const auto& t : st.todos) {
                max_id = std::max(max_id, std::atoi(t.id.c_str()));
            }
            std::string nid = std::to_string(max_id + 1);
            std::string title = std::string(tr("Tugas fokus #", "Focus task #")) + std::to_string(st.todos.size() + 1);
            st.todos.insert(st.todos.begin(), { nid, title, false });
            emit_todo_snap();
            emit_act({ "module:to_do_fokus", "add_todo", nid, title, 0.0, false, 0, 0 });
        }, nullptr, nullptr });
        return 0.0f;
    }

    // 3. pomodoro
    if (mod_id == "pomodoro") {
        D2D1_COLOR_F acc = (st.pomo_mode == 0) ? flyout_rgb(0xEF4444) : flyout_rgb(0x10B981);
        popover_draw_header(ctx, "Pomodoro", std::string(tr("Sesi #", "Session #")) + std::to_string(st.pomo_sessions_done), acc);

        const int mode_secs[3] = {
            std::max(60, st.pomo_focus_sec),
            std::max(60, st.pomo_short_sec),
            std::max(60, st.pomo_long_sec),
        };
        const std::string mode_labels[3] = {
            std::string(tr("Fokus ", "Focus ")) + std::to_string(mode_secs[0] / 60) + "m",
            std::string(tr("Jeda ", "Break ")) + std::to_string(mode_secs[1] / 60) + "m",
            std::string(tr("Panjang ", "Long ")) + std::to_string(mode_secs[2] / 60) + "m",
        };
        static const char* kModeIds[3] = { "focus", "short_break", "long_break" };
        float mw = (w - 12.0f) / 3.0f;
        for (int i = 0; i < 3; ++i) {
            RectF mr{ x0 + static_cast<float>(i) * (mw + 6.0f), 56.0f, mw, 28.0f };
            std::string cid = "pop_pm_m" + std::to_string(i);
            flyout_draw_tile_bg(ctx, D2D1::RectF(mr.x, mr.y, mr.x + mr.width, mr.y + mr.height), 9.0f, st.pomo_mode == i, ctx.hovered_id == cid);
            flyout_draw_text(ctx, mode_labels[i], D2D1::RectF(mr.x, mr.y, mr.x + mr.width, mr.y + mr.height), 10.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, st.pomo_mode == i ? ctx.pal.accent_text : ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
            int target_sec = mode_secs[i];
            ctrls.push_back({ cid, mr, false, false, [&st, emit_snap, emit_act, i, target_sec]() {
                st.pomo_mode = i;
                st.pomo_running = false;
                st.pomo_seconds_left = target_sec;
                ModuleSnapshot s = make_default_module_snapshot("pomodoro");
                s.primary_text = popover_format_mmss(st.pomo_seconds_left);
                s.compact_text = s.primary_text;
                s.active = false;
                s.progress = 1.0f;
                emit_snap(s);
                emit_act({ "module:pomodoro", "set_mode", kModeIds[i], "", 0.0, false, 0, 0 });
            }, nullptr, nullptr });
        }

        // Big countdown card
        D2D1_RECT_F card = D2D1::RectF(x0, 96.0f, x1, 212.0f);
        flyout_draw_card(ctx, card, 16.0f);
        flyout_draw_text(ctx, popover_format_mmss(st.pomo_seconds_left), D2D1::RectF(x0, 108.0f, x1, 168.0f), 42.0f, DWRITE_FONT_WEIGHT_BOLD, ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
        int cur_total = mode_secs[std::clamp(st.pomo_mode, 0, 2)];
        float prog = std::clamp(1.0f - static_cast<float>(st.pomo_seconds_left) / static_cast<float>(cur_total), 0.0f, 1.0f);
        popover_draw_progress_bar(ctx, D2D1::RectF(x0 + 20.0f, 182.0f, x1 - 20.0f, 190.0f), prog, acc);

        RectF play_r{ x0, 228.0f, (w - 8.0f) * 0.62f, 36.0f };
        popover_draw_accent_btn(ctx, play_r, st.pomo_running ? tr("Jeda", "Pause") : tr("Mulai Fokus", "Start Focus"), acc, ctx.hovered_id == "pop_pm_go", ctx.pressed_id == "pop_pm_go");
        ctrls.push_back({ "pop_pm_go", play_r, false, false, [&st, emit_snap, emit_act, cur_total]() {
            st.pomo_running = !st.pomo_running;
            ModuleSnapshot s = make_default_module_snapshot("pomodoro");
            s.primary_text = popover_format_mmss(st.pomo_seconds_left);
            s.compact_text = s.primary_text;
            s.progress = std::clamp(static_cast<float>(st.pomo_seconds_left) / static_cast<float>(cur_total), 0.02f, 1.0f);
            s.active = st.pomo_running;
            emit_snap(s);
            emit_act({ "module:pomodoro", "toggle_run", "", "", 0.0, st.pomo_running, 0, 0 });
        }, nullptr, nullptr });

        RectF rst_r{ play_r.x + play_r.width + 8.0f, 228.0f, w - play_r.width - 8.0f, 36.0f };
        flyout_draw_chip(ctx, D2D1::RectF(rst_r.x, rst_r.y, rst_r.x + rst_r.width, rst_r.y + rst_r.height), 10.0f, ctx.hovered_id == "pop_pm_rst", ctx.pressed_id == "pop_pm_rst");
        flyout_draw_text(ctx, "Reset", D2D1::RectF(rst_r.x, rst_r.y, rst_r.x + rst_r.width, rst_r.y + rst_r.height), 11.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
        ctrls.push_back({ "pop_pm_rst", rst_r, false, false, [&st, emit_snap, emit_act, cur_total]() {
            st.pomo_running = false;
            st.pomo_seconds_left = cur_total;
            ModuleSnapshot s = make_default_module_snapshot("pomodoro");
            s.primary_text = popover_format_mmss(st.pomo_seconds_left);
            s.compact_text = s.primary_text;
            s.progress = 1.0f;
            s.active = false;
            emit_snap(s);
            emit_act({ "module:pomodoro", "reset", "", "", 0.0, false, 0, 0 });
        }, nullptr, nullptr });
        return 0.0f;
    }

    // 4. catat_cepat
    if (mod_id == "catat_cepat") {
        D2D1_COLOR_F acc = flyout_rgb(0xF59E0B);
        popover_draw_header(ctx, tr("Catat Cepat", "Quick Note"), std::to_string(st.quick_note.size()) + tr(" kar", " ch"), acc);
        D2D1_RECT_F box = D2D1::RectF(x0, 56.0f, x1, ctx.height - 56.0f);
        flyout_draw_card(ctx, box, 12.0f);
        std::string shown = st.quick_note + (st.note_caret_visible ? "|" : "");
        flyout_draw_multiline_text(ctx, shown, D2D1::RectF(box.left + 12.0f, box.top + 10.0f, box.right - 12.0f, box.bottom - 10.0f), 12.0f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text);

        RectF cp_r{ x0, ctx.height - 44.0f, (w - 8.0f) * 0.55f, 30.0f };
        popover_draw_accent_btn(ctx, cp_r, tr("Salin Catatan", "Copy Note"), acc, ctx.hovered_id == "pop_note_cp", ctx.pressed_id == "pop_note_cp");
        ctrls.push_back({ "pop_note_cp", cp_r, false, false, [&st]() { popover_copy_to_clipboard(st.quick_note); }, nullptr, nullptr });

        RectF clr_r{ cp_r.x + cp_r.width + 8.0f, ctx.height - 44.0f, w - cp_r.width - 8.0f, 30.0f };
        flyout_draw_chip(ctx, D2D1::RectF(clr_r.x, clr_r.y, clr_r.x + clr_r.width, clr_r.y + clr_r.height), 9.0f, ctx.hovered_id == "pop_note_clr", false);
        flyout_draw_text(ctx, tr("Bersihkan", "Clear"), D2D1::RectF(clr_r.x, clr_r.y, clr_r.x + clr_r.width, clr_r.y + clr_r.height), 11.0f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
        ctrls.push_back({ "pop_note_clr", clr_r, false, false, [&st, emit_snap, emit_act]() {
            st.quick_note.clear();
            ModuleSnapshot s = make_default_module_snapshot("catat_cepat");
            s.primary_text = tr("Catat cepat", "Quick note");
            s.secondary_text = tr("0 catatan", "0 notes");
            s.compact_text = "0";
            s.badge_text = "0";
            emit_snap(s);
            emit_act({ "module:catat_cepat", "clear_note", "", "", 0.0, false, 0, 0 });
        }, nullptr, nullptr });
        return 0.0f;
    }

    // 5. clipboard — captures real live Windows clipboard text only when sequence number changes!
    if (mod_id == "clipboard") {
        D2D1_COLOR_F acc = flyout_rgb(0x8B5CF6);
        static DWORD s_last_clip_seq = 0;
        const DWORD cur_seq = GetClipboardSequenceNumber();
        if (cur_seq != s_last_clip_seq) {
            s_last_clip_seq = cur_seq;
            std::string sys_clip = popover_read_system_clipboard();
            if (!sys_clip.empty()) {
                if (st.clipboard_items.empty() || st.clipboard_items[0] != sys_clip) {
                    st.clipboard_items.erase(std::remove(st.clipboard_items.begin(), st.clipboard_items.end(), sys_clip), st.clipboard_items.end());
                    st.clipboard_items.insert(st.clipboard_items.begin(), sys_clip);
                    if (st.clipboard_items.size() > 20) st.clipboard_items.resize(20);
                }
            }
        }
        popover_draw_header(ctx, "Clipboard", st.copied_feedback.empty() ? (std::to_string(st.clipboard_items.size()) + tr(" item", " items")) : tr("Tersalin!", "Copied!"), acc);
        const float list_top = 56.0f;
        const float list_bottom = ctx.height - 52.0f;
        const float list_h = std::max(0.0f, list_bottom - list_top);
        float max_scroll = 0.0f;
        if (st.clipboard_items.empty()) {
            flyout_draw_card(ctx, D2D1::RectF(x0, 58.0f, x1, 210.0f), 14.0f);
            flyout_draw_text(ctx, tr("Riwayat clipboard kosong", "Clipboard history empty"), D2D1::RectF(x0 + 14.0f, 108.0f, x1 - 14.0f, 134.0f), 12.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
            flyout_draw_text(ctx, tr("Salin teks apa saja (Ctrl+C) untuk muncul di sini", "Copy any text (Ctrl+C) to show it here"), D2D1::RectF(x0 + 14.0f, 136.0f, x1 - 14.0f, 162.0f), 10.5f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted, DWRITE_TEXT_ALIGNMENT_CENTER);
        } else {
            constexpr float kClipH = 40.0f;
            constexpr float kClipGap = 6.0f;
            constexpr float kClipStride = kClipH + kClipGap;
            float total_h = static_cast<float>(st.clipboard_items.size()) * kClipStride - kClipGap;
            max_scroll = std::max(0.0f, total_h - list_h);
            float scroll = std::clamp(ctx.scroll_y, 0.0f, max_scroll);
            float card_w = (max_scroll > 0.5f) ? (w - 6.0f) : w;

            ctx.dc->PushAxisAlignedClip(D2D1::RectF(x0, list_top, x1, list_bottom), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
            for (size_t i = 0; i < st.clipboard_items.size(); ++i) {
                float ry = list_top + static_cast<float>(i) * kClipStride - scroll;
                if (ry + kClipH < list_top - 2.0f || ry > list_bottom + 2.0f) continue;

                RectF rr{ x0, ry, card_w, kClipH };
                std::string cid = "pop_clip_" + std::to_string(i);
                flyout_draw_card(ctx, D2D1::RectF(rr.x, rr.y, rr.x + rr.width, rr.y + rr.height), 10.0f);
                if (ctx.hovered_id == cid) {
                    flyout_draw_row_bg(ctx, D2D1::RectF(rr.x, rr.y, rr.x + rr.width, rr.y + rr.height), 10.0f, false, true);
                }
                flyout_draw_text(ctx, st.clipboard_items[i], D2D1::RectF(rr.x + 12.0f, rr.y, rr.x + rr.width - 12.0f, rr.y + rr.height), 11.5f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text);

                float hit_top = std::max(rr.y, list_top);
                float hit_bot = std::min(rr.y + rr.height, list_bottom);
                if (hit_bot > hit_top + 4.0f) {
                    RectF hit_r{ rr.x, hit_top, rr.width, hit_bot - hit_top };
                    std::string text_copy = st.clipboard_items[i];
                    ctrls.push_back({ cid, hit_r, false, false, [&st, emit_act, text_copy]() {
                        popover_copy_to_clipboard(text_copy);
                        st.copied_feedback = "ok";
                        emit_act({ "module:clipboard", "select_clip", "", text_copy, 0.0, false, 0, 0 });
                    }, nullptr, nullptr });
                }
            }
            ctx.dc->PopAxisAlignedClip();

            if (max_scroll > 0.5f && list_h > 24.0f) {
                float thumb_h = std::clamp(list_h * (list_h / std::max(list_h, total_h)), 20.0f, list_h * 0.75f);
                float thumb_y = list_top + (list_h - thumb_h) * (scroll / max_scroll);
                winrt::com_ptr<ID2D1SolidColorBrush> sb_br;
                D2D1_COLOR_F sb_col = ctx.pal.text_muted;
                sb_col.a *= 0.48f;
                if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(sb_col, sb_br.put())) && sb_br) {
                    ctx.dc->FillRoundedRectangle(
                        D2D1::RoundedRect(D2D1::RectF(x1 - 3.0f, thumb_y, x1, thumb_y + thumb_h), 1.5f, 1.5f),
                        sb_br.get()
                    );
                }
            }
        }
        RectF clr_r{ x0, ctx.height - 44.0f, w, 30.0f };
        flyout_draw_chip(ctx, D2D1::RectF(clr_r.x, clr_r.y, clr_r.x + clr_r.width, clr_r.y + clr_r.height), 9.0f, ctx.hovered_id == "pop_clip_clr", false);
        flyout_draw_text(ctx, tr("Hapus Riwayat", "Clear History"), D2D1::RectF(clr_r.x, clr_r.y, clr_r.x + clr_r.width, clr_r.y + clr_r.height), 11.0f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.danger_text, DWRITE_TEXT_ALIGNMENT_CENTER);
        ctrls.push_back({ "pop_clip_clr", clr_r, false, false, [&st, emit_snap, emit_act]() {
            s_last_clip_seq = GetClipboardSequenceNumber();
            st.clipboard_items.clear();
            st.copied_feedback.clear();
            ModuleSnapshot s = make_default_module_snapshot("clipboard");
            s.primary_text = tr("Clipboard kosong", "Empty clipboard");
            s.secondary_text = tr("0 item", "0 items");
            s.compact_text = "0";
            s.badge_text = "0";
            emit_snap(s);
            emit_act({ "module:clipboard", "clear_clipboard", "", "", 0.0, false, 0, 0 });
        }, nullptr, nullptr });
        return max_scroll;
    }

    // 6. water_tracker
    if (mod_id == "water_tracker") {
        D2D1_COLOR_F acc = flyout_rgb(0x06B6D4);
        int pct = std::clamp(st.water_ml * 100 / std::max(1, st.water_goal_ml), 0, 150);
        popover_draw_header(ctx, tr("Asupan Air", "Water Tracker"), std::to_string(pct) + "%", acc);

        D2D1_RECT_F card = D2D1::RectF(x0, 56.0f, x1, 162.0f);
        flyout_draw_card(ctx, card, 15.0f);
        float w_ratio = std::clamp(static_cast<float>(st.water_ml) / static_cast<float>(std::max(1, st.water_goal_ml)), 0.0f, 1.0f);
        popover_draw_ring_gauge(ctx, x0 + 54.0f, 109.0f, 34.0f, 6.5f, w_ratio, acc);
        flyout_draw_text(ctx, std::to_string(pct) + "%", D2D1::RectF(x0 + 20.0f, 95.0f, x0 + 88.0f, 123.0f), 15.0f, DWRITE_FONT_WEIGHT_BOLD, acc, DWRITE_TEXT_ALIGNMENT_CENTER);
        flyout_draw_text(ctx, std::to_string(st.water_ml) + " ml", D2D1::RectF(x0 + 102.0f, 74.0f, x1 - 14.0f, 112.0f), 26.0f, DWRITE_FONT_WEIGHT_BOLD, ctx.pal.text);
        flyout_draw_text(ctx, std::string(tr("Target ", "Goal ")) + std::to_string(st.water_goal_ml) + tr(" ml / hari", " ml / day"), D2D1::RectF(x0 + 102.0f, 112.0f, x1 - 14.0f, 134.0f), 11.0f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted);

        static const int kDeltas[3] = { 200, 250, 500 };
        float bw = (w - 12.0f) / 3.0f;
        auto apply_water = [&st, emit_snap, emit_act](int delta, bool is_reset) {
            st.water_ml = is_reset ? 0 : std::clamp(st.water_ml + delta, 0, 6000);
            ModuleSnapshot s = make_default_module_snapshot("water_tracker");
            s.primary_text = std::to_string(st.water_ml) + "ml";
            s.compact_text = s.primary_text;
            s.progress = std::clamp(static_cast<float>(st.water_ml) / static_cast<float>(std::max(1, st.water_goal_ml)), 0.0f, 1.0f);
            s.active = (st.water_ml >= st.water_goal_ml);
            emit_snap(s);
            if (is_reset) {
                emit_act({ "module:water_tracker", "reset_water", "", "", 0.0, false, 0, 0 });
            } else {
                emit_act({ "module:water_tracker", "add_water", "", "", static_cast<double>(delta), false, 0, 0 });
            }
        };
        for (int i = 0; i < 3; ++i) {
            RectF br{ x0 + static_cast<float>(i) * (bw + 6.0f), 178.0f, bw, 36.0f };
            std::string cid = "pop_wt_" + std::to_string(i);
            popover_draw_accent_btn(ctx, br, "+" + std::to_string(kDeltas[i]) + "ml", acc, ctx.hovered_id == cid, ctx.pressed_id == cid);
            int d = kDeltas[i];
            ctrls.push_back({ cid, br, false, false, [apply_water, d]() { apply_water(d, false); }, nullptr, nullptr });
        }

        RectF sub_r{ x0, 226.0f, (w - 8.0f) * 0.5f, 32.0f };
        flyout_draw_chip(ctx, D2D1::RectF(sub_r.x, sub_r.y, sub_r.x + sub_r.width, sub_r.y + sub_r.height), 9.0f, ctx.hovered_id == "pop_wt_sub", false);
        flyout_draw_text(ctx, "-100 ml", D2D1::RectF(sub_r.x, sub_r.y, sub_r.x + sub_r.width, sub_r.y + sub_r.height), 11.5f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
        ctrls.push_back({ "pop_wt_sub", sub_r, false, false, [apply_water]() { apply_water(-100, false); }, nullptr, nullptr });

        RectF rst_r{ sub_r.x + sub_r.width + 8.0f, 226.0f, w - sub_r.width - 8.0f, 32.0f };
        flyout_draw_chip(ctx, D2D1::RectF(rst_r.x, rst_r.y, rst_r.x + rst_r.width, rst_r.y + rst_r.height), 9.0f, ctx.hovered_id == "pop_wt_rst", false);
        flyout_draw_text(ctx, "Reset 0 ml", D2D1::RectF(rst_r.x, rst_r.y, rst_r.x + rst_r.width, rst_r.y + rst_r.height), 11.5f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text_2, DWRITE_TEXT_ALIGNMENT_CENTER);
        ctrls.push_back({ "pop_wt_rst", rst_r, false, false, [apply_water]() { apply_water(0, true); }, nullptr, nullptr });
        return 0.0f;
    }

    // 7. kalender_mini
    if (mod_id == "kalender_mini") {
        D2D1_COLOR_F acc = flyout_rgb(0x6366F1);
        SYSTEMTIME now{};
        GetLocalTime(&now);
        if (st.mini_cal_year == 0) { st.mini_cal_year = now.wYear; st.mini_cal_month = now.wMonth; }
        static const char* kMonthsId[12] = { "Januari", "Februari", "Maret", "April", "Mei", "Juni", "Juli", "Agustus", "September", "Oktober", "November", "Desember" };
        static const char* kMonthsEn[12] = { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" };
        static const char* kShortMonId[12] = { "Jan", "Feb", "Mar", "Apr", "Mei", "Jun", "Jul", "Agu", "Sep", "Okt", "Nov", "Des" };
        static const char* kShortMonEn[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
        static const char* kDaysId[7] = { "M", "S", "S", "R", "K", "J", "S" };
        static const char* kDaysEn[7] = { "S", "M", "T", "W", "T", "F", "S" };
        const char* const* kMonths = is_id_ui() ? kMonthsId : kMonthsEn;
        const char* const* kShortMon = is_id_ui() ? kShortMonId : kShortMonEn;
        const char* const* kDays = is_id_ui() ? kDaysId : kDaysEn;

        int mon_idx = std::clamp(st.mini_cal_month - 1, 0, 11);
        std::string ym = std::string(kMonths[mon_idx]) + " " + std::to_string(st.mini_cal_year);
        popover_draw_header(ctx, tr("Kalender Mini", "Mini Calendar"), std::to_string(now.wDay) + "/" + std::to_string(now.wMonth), acc);

        flyout_draw_text(ctx, ym, D2D1::RectF(x0, 52.0f, x1 - 56.0f, 76.0f), 12.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text);
        RectF prev_r{ x1 - 52.0f, 52.0f, 24.0f, 24.0f };
        RectF next_r{ x1 - 24.0f, 52.0f, 24.0f, 24.0f };
        flyout_draw_chip(ctx, D2D1::RectF(prev_r.x, prev_r.y, prev_r.x + 24.0f, prev_r.y + 24.0f), 7.0f, ctx.hovered_id == "pop_cal_p", false);
        flyout_draw_chip(ctx, D2D1::RectF(next_r.x, next_r.y, next_r.x + 24.0f, next_r.y + 24.0f), 7.0f, ctx.hovered_id == "pop_cal_n", false);
        flyout_draw_chevron_left(ctx, prev_r.x + 12.0f, prev_r.y + 12.0f, 10.0f, ctx.pal.text);
        flyout_draw_chevron_right(ctx, next_r.x + 12.0f, next_r.y + 12.0f, 10.0f, ctx.pal.text);
        ctrls.push_back({ "pop_cal_p", prev_r, false, false, [&st, emit_act]() {
            if (--st.mini_cal_month < 1) { st.mini_cal_month = 12; --st.mini_cal_year; }
            st.mini_cal_selected_day = 0;
            st.mini_cal_page = 0;
            if (emit_act) emit_act({ "module:kalender_mini", "load_month", std::to_string(st.mini_cal_year), std::to_string(st.mini_cal_month), 0.0, false, 0, 0 });
        }, nullptr, nullptr });
        ctrls.push_back({ "pop_cal_n", next_r, false, false, [&st, emit_act]() {
            if (++st.mini_cal_month > 12) { st.mini_cal_month = 1; ++st.mini_cal_year; }
            st.mini_cal_selected_day = 0;
            st.mini_cal_page = 0;
            if (emit_act) emit_act({ "module:kalender_mini", "load_month", std::to_string(st.mini_cal_year), std::to_string(st.mini_cal_month), 0.0, false, 0, 0 });
        }, nullptr, nullptr });

        const D2D1_COLOR_F red_col = ctx.pal.is_light ? flyout_rgb(0xDC2626) : flyout_rgb(0xF87171);
        const D2D1_COLOR_F red_fill = flyout_rgb(0xEF4444);
        const D2D1_COLOR_F blue_col = ctx.pal.is_light ? flyout_rgb(0x2563EB) : flyout_rgb(0x60A5FA);
        const D2D1_COLOR_F amber_col = ctx.pal.is_light ? flyout_rgb(0xD97706) : flyout_rgb(0xFBBF24);
        const D2D1_COLOR_F green_col = ctx.pal.is_light ? flyout_rgb(0x059669) : flyout_rgb(0x34D399);

        bool data_matches_view = st.mini_cal_loaded
            && st.mini_cal_loaded_year == st.mini_cal_year
            && st.mini_cal_loaded_month == st.mini_cal_month;

        auto is_fallback_holiday = [](int m, int d) -> bool {
            return (m == 1 && d == 1) || (m == 5 && d == 1) || (m == 6 && d == 1) || (m == 8 && d == 17) || (m == 12 && d == 25);
        };

        // Per-day marker flags (bit 0 = national, bit 1 = google, bit 2 = international, bit 3 = local Gili)
        uint8_t day_flags[32]{};
        if (data_matches_view) {
            for (const auto& e : st.mini_cal_entries) {
                if (e.day >= 1 && e.day <= 31) {
                    if (e.kind == "national") day_flags[e.day] |= 1u;
                    else if (e.kind == "google") day_flags[e.day] |= 2u;
                    else if (e.kind == "local") day_flags[e.day] |= 8u;
                    else day_flags[e.day] |= 4u;
                }
            }
        }

        float cw = w / 7.0f;
        for (int c = 0; c < 7; ++c) {
            D2D1_COLOR_F hdr_col = (c == 0) ? red_col : ctx.pal.text_muted;
            flyout_draw_text(ctx, kDays[c], D2D1::RectF(x0 + c * cw, 80.0f, x0 + (c + 1) * cw, 96.0f), 10.0f, DWRITE_FONT_WEIGHT_BOLD, hdr_col, DWRITE_TEXT_ALIGNMENT_CENTER);
        }
        int first_dow = dow_greg(st.mini_cal_year, st.mini_cal_month, 1);
        int dim = days_in_month_greg(st.mini_cal_year, st.mini_cal_month);
        int num_rows = (first_dow + dim + 6) / 7;
        const float grid_top = 98.0f;
        const float row_h = 25.0f;

        for (int d = 1; d <= dim; ++d) {
            int cell = first_dow + d - 1;
            int row = cell / 7;
            int col = cell % 7;
            float cx = x0 + col * cw;
            float cy = grid_top + row * row_h;
            bool is_today = (st.mini_cal_year == now.wYear && st.mini_cal_month == now.wMonth && d == now.wDay);
            bool is_sel = (st.mini_cal_selected_day == d);
            bool has_nat = data_matches_view ? ((day_flags[d] & 1u) != 0) : is_fallback_holiday(st.mini_cal_month, d);
            bool has_goog = data_matches_view && ((day_flags[d] & 2u) != 0);
            bool has_local = data_matches_view && ((day_flags[d] & 8u) != 0);
            bool has_intl = data_matches_view && ((day_flags[d] & 4u) != 0);
            bool is_red_day = (col == 0) || has_nat;
            std::string did = "pop_cal_d_" + std::to_string(d);

            if (is_today) {
                winrt::com_ptr<ID2D1SolidColorBrush> br;
                if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(is_red_day ? red_fill : acc, br.put())) && br) {
                    ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx + cw * 0.5f, cy + 10.5f), 10.5f, 10.5f), br.get());
                }
            } else if (is_sel || ctx.hovered_id == did) {
                winrt::com_ptr<ID2D1SolidColorBrush> br;
                D2D1_COLOR_F ring = is_sel ? acc : ctx.pal.card_border;
                if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(ring, br.put())) && br) {
                    ctx.dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx + cw * 0.5f, cy + 10.5f), 10.2f, 10.2f), br.get(), is_sel ? 1.3f : 0.9f);
                }
            }

            // Bottom indicator dots for holidays / Google / local Gili events
            D2D1_COLOR_F dots[3]{};
            int dot_n = 0;
            if (has_nat && !is_today) dots[dot_n++] = red_col;
            if (has_goog && dot_n < 3) dots[dot_n++] = blue_col;
            if (has_local && dot_n < 3) dots[dot_n++] = green_col;
            if (has_intl && dot_n < 2 && !has_nat) dots[dot_n++] = amber_col;
            for (int di = 0; di < dot_n; ++di) {
                float dx_off = (dot_n == 1) ? 0.0f : (dot_n == 2 ? (di == 0 ? -2.4f : 2.4f) : ((di - 1) * 4.2f));
                winrt::com_ptr<ID2D1SolidColorBrush> dot_br;
                if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(dots[di], dot_br.put())) && dot_br) {
                    ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx + cw * 0.5f + dx_off, cy + 22.0f), 1.6f, 1.6f), dot_br.get());
                }
            }

            D2D1_COLOR_F day_col = is_today ? ctx.pal.accent_text : (is_red_day ? red_col : ctx.pal.text);
            DWRITE_FONT_WEIGHT day_w = is_today ? DWRITE_FONT_WEIGHT_BOLD : (is_red_day ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_REGULAR);
            flyout_draw_text(ctx, std::to_string(d), D2D1::RectF(cx, cy, cx + cw, cy + 21.0f), 11.0f, day_w, day_col, DWRITE_TEXT_ALIGNMENT_CENTER);

            int day_val = d;
            ctrls.push_back({ did, RectF{ cx, cy, cw, row_h }, false, false, [&st, day_val]() {
                st.mini_cal_selected_day = (st.mini_cal_selected_day == day_val) ? 0 : day_val;
                st.mini_cal_page = 0;
            }, nullptr, nullptr });
        }

        // Bottom Holidays & Google Calendar section
        float div_y = grid_top + num_rows * row_h + 6.0f;
        {
            winrt::com_ptr<ID2D1SolidColorBrush> sep_br;
            if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(ctx.pal.separator, sep_br.put())) && sep_br) {
                ctx.dc->DrawLine(D2D1::Point2F(x0, div_y), D2D1::Point2F(x1, div_y), sep_br.get(), 1.0f);
            }
        }

        float bar_y = div_y + 7.0f;
        if (st.mini_cal_selected_day > 0) {
            std::string sel_lbl = std::to_string(st.mini_cal_selected_day) + " " + kShortMon[mon_idx] + "  x";
            RectF clr_r{ x0, bar_y, 82.0f, 19.0f };
            flyout_draw_chip(ctx, D2D1::RectF(clr_r.x, clr_r.y, clr_r.x + clr_r.width, clr_r.y + clr_r.height), 6.0f, ctx.hovered_id == "pop_cal_clr", true);
            flyout_draw_text(ctx, sel_lbl, D2D1::RectF(clr_r.x + 6.0f, clr_r.y, clr_r.x + clr_r.width - 4.0f, clr_r.y + clr_r.height), 9.8f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.accent_text, DWRITE_TEXT_ALIGNMENT_CENTER);
            ctrls.push_back({ "pop_cal_clr", clr_r, false, false, [&st]() { st.mini_cal_selected_day = 0; st.mini_cal_page = 0; }, nullptr, nullptr });
        } else {
            std::string region_lbl = st.mini_cal_country_code.empty()
                ? tr("Hari Libur", "Holidays")
                : (st.mini_cal_country_code + " · " + st.mini_cal_country_name);
            flyout_draw_text(ctx, region_lbl, D2D1::RectF(x0, bar_y, x1 - 96.0f, bar_y + 19.0f), 10.2f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text_2);
        }

        // Right badge: Google Calendar connection status / quick connect
        RectF gcal_r{ x1 - 92.0f, bar_y, 92.0f, 19.0f };
        if (st.mini_cal_google_connected) {
            winrt::com_ptr<ID2D1SolidColorBrush> gdot;
            if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(green_col, gdot.put())) && gdot) {
                ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(gcal_r.x + 14.0f, bar_y + 9.5f), 2.8f, 2.8f), gdot.get());
            }
            flyout_draw_text(ctx, "Google Cal", D2D1::RectF(gcal_r.x + 21.0f, bar_y, gcal_r.x + gcal_r.width, bar_y + 19.0f), 9.8f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text_2, DWRITE_TEXT_ALIGNMENT_TRAILING);
        } else {
            flyout_draw_chip(ctx, D2D1::RectF(gcal_r.x, gcal_r.y, gcal_r.x + gcal_r.width, gcal_r.y + gcal_r.height), 6.0f, ctx.hovered_id == "pop_cal_gcal", false);
            flyout_draw_text(ctx, "+ Google Cal", D2D1::RectF(gcal_r.x + 4.0f, gcal_r.y, gcal_r.x + gcal_r.width - 4.0f, gcal_r.y + gcal_r.height), 9.6f, DWRITE_FONT_WEIGHT_SEMI_BOLD, blue_col, DWRITE_TEXT_ALIGNMENT_CENTER);
            ctrls.push_back({ "pop_cal_gcal", gcal_r, false, false, [emit_act]() {
                if (emit_act) emit_act({ "module:kalender_mini", "open_cal_settings", "", "", 0.0, false, 0, 0 });
            }, nullptr, nullptr });
        }

        // Filtered list of holidays & Google Calendar events for the viewed month (or selected day)
        std::vector<const PopoverCalendarEntry*> visible_items;
        if (data_matches_view) {
            for (const auto& e : st.mini_cal_entries) {
                if (st.mini_cal_selected_day > 0 && e.day != st.mini_cal_selected_day) continue;
                visible_items.push_back(&e);
            }
        }

        float list_top = bar_y + 24.0f;
        if (!data_matches_view) {
            flyout_draw_text(ctx, tr("Memuat hari libur & agenda...", "Loading holidays & events..."),
                D2D1::RectF(x0, list_top + 4.0f, x1, list_top + 30.0f), 10.4f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted, DWRITE_TEXT_ALIGNMENT_CENTER);
            return 0.0f;
        }

        if (visible_items.empty()) {
            std::string empty_msg = st.mini_cal_selected_day > 0
                ? tr("Tidak ada libur atau agenda di tanggal ini", "No holidays or events on this date")
                : tr("Tidak ada hari libur atau acara bulan ini", "No holidays or events this month");
            flyout_draw_text(ctx, empty_msg,
                D2D1::RectF(x0, list_top + 4.0f, x1, list_top + 30.0f), 10.3f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted, DWRITE_TEXT_ALIGNMENT_CENTER);
            return 0.0f;
        }

        const int total_items = static_cast<int>(visible_items.size());
        const int total_pages = std::max(1, (total_items + kMiniCalPageSize - 1) / kMiniCalPageSize);
        st.mini_cal_page = std::clamp(st.mini_cal_page, 0, total_pages - 1);
        const int start_idx = st.mini_cal_page * kMiniCalPageSize;
        const int end_idx = std::min(total_items, start_idx + kMiniCalPageSize);

        for (int i = start_idx; i < end_idx; ++i) {
            const auto& e = *visible_items[static_cast<size_t>(i)];
            float ry = list_top + static_cast<float>(i - start_idx) * kMiniCalItemStride;

            D2D1_RECT_F card_rc = D2D1::RectF(x0, ry, x1, ry + kMiniCalItemH);
            flyout_draw_card(ctx, card_rc, 8.0f);

            D2D1_COLOR_F tag_col = (e.kind == "google") ? blue_col : (e.kind == "local" ? green_col : (e.kind == "national" ? red_col : amber_col));
            winrt::com_ptr<ID2D1SolidColorBrush> bar_br;
            if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(tag_col, bar_br.put())) && bar_br) {
                ctx.dc->FillRoundedRectangle(
                    D2D1::RoundedRect(D2D1::RectF(x0 + 6.0f, ry + 6.0f, x0 + 9.0f, ry + kMiniCalItemH - 6.0f), 1.5f, 1.5f),
                    bar_br.get()
                );
            }

            std::string date_lbl = std::to_string(e.day) + " " + kShortMon[mon_idx];
            flyout_draw_text(ctx, date_lbl, D2D1::RectF(x0 + 14.0f, ry, x0 + 56.0f, ry + kMiniCalItemH), 10.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, tag_col);

            std::string right_tag;
            if (e.kind == "google" || e.kind == "local") {
                right_tag = (e.time.empty() || e.time == "all_day") ? tr("Seharian", "All day") : e.time;
            } else if (e.kind == "national") {
                right_tag = tr("Nasional", "National");
            } else {
                right_tag = tr("Global", "Global");
            }
            flyout_draw_text(ctx, e.title, D2D1::RectF(x0 + 58.0f, ry, x1 - 58.0f, ry + kMiniCalItemH), 10.6f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text);
            flyout_draw_text(ctx, right_tag, D2D1::RectF(x1 - 56.0f, ry, x1 - 8.0f, ry + kMiniCalItemH), 9.4f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text_muted, DWRITE_TEXT_ALIGNMENT_TRAILING);
        }

        // Pagination slider bar when > 3 events/holidays exist
        if (total_pages > 1) {
            const float pg_y = list_top + static_cast<float>(kMiniCalPageSize) * kMiniCalItemStride - kMiniCalItemGap + 8.0f;
            const float pg_h = 22.0f;
            const float btn_w = 24.0f;
            RectF p_prev{ x0, pg_y, btn_w, pg_h };
            RectF p_next{ x1 - btn_w, pg_y, btn_w, pg_h };

            bool can_prev = (st.mini_cal_page > 0);
            bool can_next = (st.mini_cal_page + 1 < total_pages);

            flyout_draw_chip(ctx, D2D1::RectF(p_prev.x, p_prev.y, p_prev.x + p_prev.width, p_prev.y + p_prev.height), 7.0f, can_prev && ctx.hovered_id == "pop_cal_pg_prev", false);
            flyout_draw_chip(ctx, D2D1::RectF(p_next.x, p_next.y, p_next.x + p_next.width, p_next.y + p_next.height), 7.0f, can_next && ctx.hovered_id == "pop_cal_pg_next", false);
            D2D1_COLOR_F prev_c = can_prev ? ctx.pal.text : ctx.pal.text_muted;
            D2D1_COLOR_F next_c = can_next ? ctx.pal.text : ctx.pal.text_muted;
            if (!can_prev) prev_c.a *= 0.40f;
            if (!can_next) next_c.a *= 0.40f;
            flyout_draw_chevron_left(ctx, p_prev.x + btn_w * 0.5f, pg_y + pg_h * 0.5f, 8.5f, prev_c);
            flyout_draw_chevron_right(ctx, p_next.x + btn_w * 0.5f, pg_y + pg_h * 0.5f, 8.5f, next_c);

            if (can_prev) {
                ctrls.push_back({ "pop_cal_pg_prev", p_prev, false, false, [&st]() {
                    st.mini_cal_page = std::max(0, st.mini_cal_page - 1);
                }, nullptr, nullptr });
            }
            if (can_next) {
                ctrls.push_back({ "pop_cal_pg_next", p_next, false, false, [&st, total_pages]() {
                    st.mini_cal_page = std::min(total_pages - 1, st.mini_cal_page + 1);
                }, nullptr, nullptr });
            }

            // Interactive pill-slider dots centered between < and >
            const int max_dots = std::min(total_pages, 6);
            int win_start = 0;
            if (total_pages > max_dots) {
                win_start = std::clamp(st.mini_cal_page - max_dots / 2, 0, total_pages - max_dots);
            }
            const float dot_h = 5.0f;
            const float dot_w = 5.0f;
            const float active_w = 18.0f;
            const float dot_gap = 6.0f;
            float dots_w = active_w + static_cast<float>(max_dots - 1) * dot_w + static_cast<float>(max_dots - 1) * dot_gap;
            std::string page_lbl = std::to_string(st.mini_cal_page + 1) + "/" + std::to_string(total_pages);
            const float lbl_w = 28.0f;
            const float total_mid_w = dots_w + 8.0f + lbl_w;
            float dx = (x0 + x1 - total_mid_w) * 0.5f;
            const float dcy = pg_y + pg_h * 0.5f;

            for (int di = 0; di < max_dots; ++di) {
                int p_idx = win_start + di;
                bool is_cur = (p_idx == st.mini_cal_page);
                float dw = is_cur ? active_w : dot_w;
                D2D1_RECT_F dr = D2D1::RectF(dx, dcy - dot_h * 0.5f, dx + dw, dcy + dot_h * 0.5f);
                D2D1_COLOR_F dc = is_cur ? acc : ctx.pal.text_muted;
                if (!is_cur) dc.a *= 0.42f;
                winrt::com_ptr<ID2D1SolidColorBrush> dbr;
                if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(dc, dbr.put())) && dbr) {
                    ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(dr, dot_h * 0.5f, dot_h * 0.5f), dbr.get());
                }
                std::string dot_id = "pop_cal_dot_" + std::to_string(p_idx);
                ctrls.push_back({ dot_id, RectF{ dx - 2.0f, pg_y, dw + 4.0f, pg_h }, false, false, [&st, p_idx]() {
                    st.mini_cal_page = p_idx;
                }, nullptr, nullptr });
                dx += dw + dot_gap;
            }
            flyout_draw_text(ctx, page_lbl, D2D1::RectF(dx + 2.0f, pg_y, dx + 2.0f + lbl_w, pg_y + pg_h), 9.6f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text_muted, DWRITE_TEXT_ALIGNMENT_LEADING);
        }
        return 0.0f;
    }

    // 8. streak_kebiasaan
    if (mod_id == "streak_kebiasaan") {
        D2D1_COLOR_F acc = flyout_rgb(0xF97316);
        int done = 0;
        for (const auto& h : st.habits) if (h.done_today) ++done;
        popover_draw_header(ctx, tr("Streak Kebiasaan", "Habit Streak"), std::to_string(done) + "/" + std::to_string(st.habits.size()), acc);
        float y = 56.0f;
        for (size_t i = 0; i < st.habits.size(); ++i) {
            auto& h = st.habits[i];
            RectF rr{ x0, y, w, 46.0f };
            std::string cid = "pop_hab_" + std::to_string(i);
            flyout_draw_card(ctx, D2D1::RectF(rr.x, rr.y, rr.x + rr.width, rr.y + rr.height), 11.0f);
            if (ctx.hovered_id == cid) {
                flyout_draw_row_bg(ctx, D2D1::RectF(rr.x, rr.y, rr.x + rr.width, rr.y + rr.height), 11.0f, false, true);
            }
            flyout_draw_radio(ctx, rr.x + 16.0f, rr.y + 23.0f, h.done_today);
            flyout_draw_text(ctx, h.name, D2D1::RectF(rr.x + 32.0f, rr.y + 6.0f, rr.x + rr.width - 54.0f, rr.y + 24.0f), 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text);
            flyout_draw_text(ctx, h.done_today ? tr("Tercapai hari ini", "Completed today") : tr("Belum dicentang", "Not checked yet"), D2D1::RectF(rr.x + 32.0f, rr.y + 24.0f, rr.x + rr.width - 54.0f, rr.y + 40.0f), 10.0f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted);
            flyout_draw_text(ctx, std::to_string(h.streak) + tr(" hr", " d"), D2D1::RectF(rr.x + rr.width - 50.0f, rr.y, rr.x + rr.width - 10.0f, rr.y + rr.height), 12.0f, DWRITE_FONT_WEIGHT_BOLD, acc, DWRITE_TEXT_ALIGNMENT_TRAILING);

            size_t idx = i;
            ctrls.push_back({ cid, rr, false, false, [&st, emit_snap, emit_act, idx]() {
                if (idx < st.habits.size()) {
                    st.habits[idx].done_today = !st.habits[idx].done_today;
                    st.habits[idx].streak += st.habits[idx].done_today ? 1 : -1;
                    st.habits[idx].streak = std::max(0, st.habits[idx].streak);
                    int mx = 0;
                    int done_cnt = 0;
                    for (const auto& hb : st.habits) {
                        mx = std::max(mx, hb.streak);
                        if (hb.done_today) ++done_cnt;
                    }
                    ModuleSnapshot s = make_default_module_snapshot("streak_kebiasaan");
                    s.primary_text = std::to_string(mx) + tr(" hari", " days");
                    s.compact_text = std::to_string(mx) + tr("h", "d");
                    s.active_index = std::clamp(done_cnt + (mx > 0 ? 3 : 0), 0, 7);
                    s.active = (done_cnt > 0);
                    emit_snap(s);
                    emit_act({ "module:streak_kebiasaan", "toggle_habit", st.habits[idx].id, "", static_cast<double>(st.habits[idx].streak), st.habits[idx].done_today, 0, 0 });
                }
            }, nullptr, nullptr });
            y += 52.0f;
        }
        return 0.0f;
    }

    return 0.0f;
}

} // namespace gili
