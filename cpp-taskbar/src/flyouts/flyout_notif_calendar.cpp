#include "flyouts/flyout_notif_calendar.h"
#include "core/i18n.h"
#include "notch/notch_app_logos.h"
#include "widgets/module_visuals.h"

#include <Windows.h>
#include <algorithm>
#include <cctype>
#include <cstdio>

namespace gili {

namespace {

bool is_leap_year(int y) {
    return (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0);
}

int days_in_month(int y, int m_1_12) {
    static constexpr int kDays[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    if (m_1_12 == 2 && is_leap_year(y)) return 29;
    return kDays[std::clamp(m_1_12 - 1, 0, 11)];
}

// Sakamoto's algorithm: 0=Sunday .. 6=Saturday
int day_of_week(int y, int m, int d) {
    static constexpr int t[12] = { 0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4 };
    if (m < 3) y -= 1;
    return (y + y / 4 - y / 100 + y / 400 + t[m - 1] + d) % 7;
}

} // namespace

float draw_notif_calendar_flyout(
    FlyoutDrawCtx& ctx,
    NotifCalendarFlyoutState& state,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void(const FlyoutActionEvent&)>& emit_action,
    const std::function<void()>& close_flyout
) {
    const float pad = 14.0f;
    const float x0 = pad;
    const float x1 = ctx.width - pad;
    const float w_inner = x1 - x0;

    // Compute calendar + focus footer height first so notifications cleanly take the rest
    SYSTEMTIME now{};
    GetLocalTime(&now);
    const int today_y = now.wYear;
    const int today_m = now.wMonth;
    const int today_d = now.wDay;
    const int today_dow = now.wDayOfWeek;

    int total_m = (today_y * 12 + (today_m - 1)) + state.view_month_offset;
    int view_y = total_m / 12;
    int view_m = (total_m % 12) + 1;
    if (view_m <= 0) {
        view_m += 12;
        view_y -= 1;
    }

    const int first_dow = day_of_week(view_y, view_m, 1);
    const int dim = days_in_month(view_y, view_m);
    const int prev_m = (view_m == 1) ? 12 : (view_m - 1);
    const int prev_y = (view_m == 1) ? (view_y - 1) : view_y;
    const int prev_dim = days_in_month(prev_y, prev_m);
    const int total_cells = ((first_dow + dim + 6) / 7) * 7;
    const int grid_rows = total_cells / 7;

    const float focus_bar_h = 38.0f;
    const float cal_header_h = 28.0f;
    const float cal_expanded_h = state.calendar_collapsed
        ? 0.0f
        : (28.0f + 20.0f + static_cast<float>(grid_rows) * 26.0f + 8.0f);
    const float bottom_section_h = cal_header_h + cal_expanded_h + focus_bar_h + 10.0f;
    const float sep_y = ctx.height - pad - bottom_section_h - 8.0f;

    // 1. NOTIFICATIONS HEADER
    const float notif_top = pad;
    const float header_h = 32.0f;
    flyout_draw_text(ctx, tr("Notifikasi", "Notifications"), D2D1::RectF(x0, notif_top, x0 + 104.0f, notif_top + header_h), 14.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text);

    if (!state.notifications.empty()) {
        std::string cnt = std::to_string(state.notifications.size());
        float cw = std::max(22.0f, static_cast<float>(cnt.size()) * 7.0f + 12.0f);
        float badge_x = is_id_ui() ? (x0 + 80.0f) : (x0 + 98.0f);
        D2D1_RECT_F cr = D2D1::RectF(badge_x, notif_top + 6.0f, badge_x + cw, notif_top + 26.0f);
        flyout_draw_chip(ctx, cr, 10.0f, false, false);
        flyout_draw_text(ctx, cnt, cr, 11.0f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text_2, DWRITE_TEXT_ALIGNMENT_CENTER);
    }

    // Right controls: DND Moon toggle + Clear All button
    float right_cursor = x1;
    if (!state.notifications.empty()) {
        const std::string clr_lbl = state.confirm_clear_all ? tr("Yakin hapus?", "Confirm clear?") : tr("Hapus semua", "Clear all");
        const float clr_w = state.confirm_clear_all ? (is_id_ui() ? 98.0f : 106.0f) : (is_id_ui() ? 96.0f : 82.0f);
        right_cursor -= clr_w;
        RectF clr_r{ right_cursor, notif_top + 2.0f, clr_w, 28.0f };
        bool clhov = (ctx.hovered_id == "nc_clear_all");
        if (state.confirm_clear_all) {
            winrt::com_ptr<ID2D1SolidColorBrush> dbg, dbd;
            ctx.dc->CreateSolidColorBrush(ctx.pal.danger_bg, dbg.put());
            ctx.dc->CreateSolidColorBrush(flyout_rgb(0xef4444, 0.80f), dbd.put());
            D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(D2D1::RectF(clr_r.x, clr_r.y, clr_r.x + clr_r.width, clr_r.y + clr_r.height), 8.0f, 8.0f);
            if (dbg) ctx.dc->FillRoundedRectangle(rr, dbg.get());
            if (dbd) ctx.dc->DrawRoundedRectangle(rr, dbd.get(), 1.0f);
        } else {
            flyout_draw_chip(ctx, D2D1::RectF(clr_r.x, clr_r.y, clr_r.x + clr_r.width, clr_r.y + clr_r.height), 8.0f, clhov, false);
        }
        D2D1_COLOR_F cc = state.confirm_clear_all ? ctx.pal.danger_text : ctx.pal.text_2;
        flyout_draw_trash_icon(ctx, clr_r.x + 13.0f, clr_r.y + 14.0f, 11.5f, cc);
        flyout_draw_text(ctx, clr_lbl, D2D1::RectF(clr_r.x + 22.0f, clr_r.y, clr_r.x + clr_r.width - 4.0f, clr_r.y + 28.0f), 11.0f, DWRITE_FONT_WEIGHT_MEDIUM, cc);
        out_controls.push_back({
            "nc_clear_all",
            clr_r,
            false,
            false,
            [&state, emit_action]() {
                if (!state.confirm_clear_all) {
                    state.confirm_clear_all = true;
                    return;
                }
                state.confirm_clear_all = false;
                state.notifications.clear();
                emit_action({ "notificationsCalendar", "clear_all_notifications", "", "", 0.0, false, 0, 0 });
            },
            nullptr,
            nullptr,
        });
        right_cursor -= 6.0f;
    }

    {
        right_cursor -= 28.0f;
        RectF dnd_r{ right_cursor, notif_top + 2.0f, 28.0f, 28.0f };
        bool dhov = (ctx.hovered_id == "nc_dnd");
        if (state.dnd_active) {
            winrt::com_ptr<ID2D1SolidColorBrush> abr;
            ctx.dc->CreateSolidColorBrush(ctx.pal.accent, abr.put());
            if (abr) ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(dnd_r.x, dnd_r.y, dnd_r.x + 28.0f, dnd_r.y + 28.0f), 8.0f, 8.0f), abr.get());
        } else {
            flyout_draw_chip(ctx, D2D1::RectF(dnd_r.x, dnd_r.y, dnd_r.x + 28.0f, dnd_r.y + 28.0f), 8.0f, dhov, false);
        }
        flyout_draw_moon_icon(ctx, dnd_r.x + 14.0f, dnd_r.y + 14.0f, 13.5f, state.dnd_active ? ctx.pal.accent_text : ctx.pal.text_2);
        out_controls.push_back({
            "nc_dnd",
            dnd_r,
            false,
            false,
            [&state, emit_action]() {
                state.dnd_active = !state.dnd_active;
                emit_action({ "notificationsCalendar", "toggle_dnd", "", "", 0.0, state.dnd_active, 0, 0 });
            },
            nullptr,
            nullptr,
        });
    }

    // Scrollable Notification List
    const float list_top = notif_top + header_h + 6.0f;
    const float list_bottom = sep_y - 8.0f;
    const float list_h = std::max(60.0f, list_bottom - list_top);
    ctx.dc->PushAxisAlignedClip(D2D1::RectF(x0 - 2.0f, list_top, x1 + 2.0f, list_bottom), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

    float max_scroll = 0.0f;
    if (state.notifications.empty()) {
        float ecy = list_top + list_h * 0.45f;
        D2D1_COLOR_F dim_col = ctx.pal.text_muted;
        dim_col.a *= 0.65f;
        flyout_draw_bell_icon(ctx, x0 + w_inner * 0.5f, ecy - 18.0f, 20.0f, false, dim_col);
        flyout_draw_text(ctx, tr("Tidak ada notifikasi baru", "No new notifications"), D2D1::RectF(x0, ecy, x1, ecy + 20.0f), 12.0f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text_muted, DWRITE_TEXT_ALIGNMENT_CENTER);
        flyout_draw_text(ctx, tr("Anda sudah mengetahui semuanya", "You're all caught up"), D2D1::RectF(x0, ecy + 20.0f, x1, ecy + 36.0f), 10.5f, DWRITE_FONT_WEIGHT_REGULAR, dim_col, DWRITE_TEXT_ALIGNMENT_CENTER);
    } else {
        float cy = list_top - ctx.scroll_y;
        for (size_t i = 0; i < state.notifications.size() && i < 12; ++i) {
            const auto& item = state.notifications[i];
            const float card_h = 72.0f;
            if (cy + card_h >= list_top - 4.0f && cy <= list_bottom + 4.0f) {
                std::string cid = "nc_item_" + std::to_string(i);
                std::string xid = "nc_dismiss_" + std::to_string(i);
                RectF cr{ x0, cy, w_inner, card_h };
                bool hov = (ctx.hovered_id == cid || ctx.hovered_id == xid);
                flyout_draw_card(ctx, D2D1::RectF(cr.x, cr.y, cr.x + cr.width, cr.y + cr.height), 14.0f);
                if (hov) {
                    flyout_draw_row_bg(ctx, D2D1::RectF(cr.x, cr.y, cr.x + cr.width, cr.y + cr.height), 14.0f, false, true);
                }

                // App badge + app name + time + X button
                D2D1_RECT_F badge = D2D1::RectF(cr.x + 10.0f, cr.y + 8.0f, cr.x + 26.0f, cr.y + 24.0f);
                draw_notch_app_logo_box(ctx.dc, badge, 5.0f, item.app_name, "message", false, 1.0f, true, item.aumid);

                flyout_draw_text(ctx, item.app_name, D2D1::RectF(cr.x + 32.0f, cr.y + 7.0f, cr.x + cr.width - 72.0f, cr.y + 24.0f), 10.5f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text_muted);
                flyout_draw_text(ctx, item.time_str, D2D1::RectF(cr.x + cr.width - 70.0f, cr.y + 7.0f, cr.x + cr.width - 28.0f, cr.y + 24.0f), 10.0f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted, DWRITE_TEXT_ALIGNMENT_TRAILING);

                RectF xr{ cr.x + cr.width - 24.0f, cr.y + 6.0f, 18.0f, 18.0f };
                flyout_draw_close_x(ctx, xr.x + 9.0f, xr.y + 9.0f, 8.5f, (ctx.hovered_id == xid) ? ctx.pal.text : ctx.pal.text_muted, 1.5f);

                flyout_draw_text(ctx, item.title, D2D1::RectF(cr.x + 10.0f, cr.y + 26.0f, cr.x + cr.width - 10.0f, cr.y + 44.0f), 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text);
                flyout_draw_text(ctx, item.body, D2D1::RectF(cr.x + 10.0f, cr.y + 44.0f, cr.x + cr.width - 10.0f, cr.y + 64.0f), 11.0f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_2);

                const float xr_top = std::max(xr.y, list_top);
                const float xr_bot = std::min(xr.y + xr.height, list_bottom);
                if (xr_bot > xr_top) {
                    out_controls.push_back({
                        xid,
                        RectF{ xr.x, xr_top, xr.width, xr_bot - xr_top },
                        false,
                        true,
                        [&state, emit_action, nid = item.id]() {
                            state.notifications.erase(
                                std::remove_if(state.notifications.begin(), state.notifications.end(), [&](const NotificationCardData& d) { return d.id == nid; }),
                                state.notifications.end()
                            );
                            emit_action({ "notificationsCalendar", "dismiss_notification", nid, "", 0.0, false, 0, 0 });
                        },
                        nullptr,
                        nullptr,
                    });
                }
                const float cr_top = std::max(cr.y, list_top);
                const float cr_bot = std::min(cr.y + cr.height, list_bottom);
                if (cr_bot > cr_top) {
                    out_controls.push_back({
                        cid,
                        RectF{ cr.x, cr_top, cr.width, cr_bot - cr_top },
                        false,
                        true,
                        [emit_action, close_flyout, item]() {
                            emit_action({ "notificationsCalendar", "open_notification", item.id, item.app_name, 0.0, false, 0, 0 });
                            close_flyout();
                        },
                        nullptr,
                        nullptr,
                    });
                }
            }
            cy += card_h + 8.0f;
        }
        max_scroll = std::max(0.0f, (cy + ctx.scroll_y) - list_top - list_h);
    }
    ctx.dc->PopAxisAlignedClip();

    // 2. SEPARATOR + CALENDAR SECTION
    flyout_draw_separator(ctx, x0, x1, sep_y);
    float y = sep_y + 8.0f;

    static const char* kDaysId[7] = { "Minggu", "Senin", "Selasa", "Rabu", "Kamis", "Jumat", "Sabtu" };
    static const char* kDaysEn[7] = { "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" };
    static const char* kMonthsId[12] = {
        "Januari", "Februari", "Maret", "April", "Mei", "Juni",
        "Juli", "Agustus", "September", "Oktober", "November", "Desember"
    };
    static const char* kMonthsEn[12] = {
        "January", "February", "March", "April", "May", "June",
        "July", "August", "September", "October", "November", "December"
    };
    static const char* kDayShortId[7] = { "Min", "Sen", "Sel", "Rab", "Kam", "Jum", "Sab" };
    static const char* kDayShortEn[7] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
    const char** kDays = is_id_ui() ? kDaysId : kDaysEn;
    const char** kMonths = is_id_ui() ? kMonthsId : kMonthsEn;
    const char** kDayShort = is_id_ui() ? kDayShortId : kDayShortEn;

    char today_buf[64]{};
    std::snprintf(today_buf, sizeof(today_buf), "%s, %d %s %d", kDays[today_dow % 7], today_d, kMonths[std::clamp(today_m - 1, 0, 11)], today_y);
    flyout_draw_text(ctx, today_buf, D2D1::RectF(x0, y, x1 - 32.0f, y + cal_header_h), 13.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text);

    RectF col_r{ x1 - 24.0f, y + 2.0f, 24.0f, 24.0f };
    bool col_hov = (ctx.hovered_id == "nc_cal_collapse");
    flyout_draw_chip(ctx, D2D1::RectF(col_r.x, col_r.y, col_r.x + 24.0f, col_r.y + 24.0f), 6.0f, col_hov, false);
    if (state.calendar_collapsed) {
        flyout_draw_chevron_right(ctx, col_r.x + 12.0f, col_r.y + 12.0f, 11.5f, ctx.pal.text_2);
    } else {
        flyout_draw_chevron_down(ctx, col_r.x + 12.0f, col_r.y + 12.0f, 11.5f, ctx.pal.text_2);
    }
    out_controls.push_back({ "nc_cal_collapse", col_r, false, false, [&state]() { state.calendar_collapsed = !state.calendar_collapsed; }, nullptr, nullptr });
    y += cal_header_h;

    if (!state.calendar_collapsed) {
        // Month bar
        char m_buf[48]{};
        std::snprintf(m_buf, sizeof(m_buf), "%s %d", kMonths[std::clamp(view_m - 1, 0, 11)], view_y);
        flyout_draw_text(ctx, m_buf, D2D1::RectF(x0, y, x0 + 150.0f, y + 28.0f), 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text);

        if (state.view_month_offset != 0) {
            RectF td_r{ x0 + 135.0f, y + 4.0f, 54.0f, 20.0f };
            flyout_draw_chip(ctx, D2D1::RectF(td_r.x, td_r.y, td_r.x + td_r.width, td_r.y + td_r.height), 10.0f, ctx.hovered_id == "nc_today", false);
            flyout_draw_text(ctx, tr("Hari ini", "Today"), D2D1::RectF(td_r.x, td_r.y, td_r.x + td_r.width, td_r.y + td_r.height), 10.0f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.link, DWRITE_TEXT_ALIGNMENT_CENTER);
            out_controls.push_back({ "nc_today", td_r, false, false, [&state]() { state.view_month_offset = 0; }, nullptr, nullptr });
        }

        RectF prev_m_r{ x1 - 52.0f, y + 2.0f, 24.0f, 24.0f };
        RectF next_m_r{ x1 - 24.0f, y + 2.0f, 24.0f, 24.0f };
        if (ctx.hovered_id == "nc_prev_m") flyout_draw_chip(ctx, D2D1::RectF(prev_m_r.x, prev_m_r.y, prev_m_r.x + 24.0f, prev_m_r.y + 24.0f), 6.0f, true, false);
        if (ctx.hovered_id == "nc_next_m") flyout_draw_chip(ctx, D2D1::RectF(next_m_r.x, next_m_r.y, next_m_r.x + 24.0f, next_m_r.y + 24.0f), 6.0f, true, false);
        flyout_draw_chevron_left(ctx, prev_m_r.x + 12.0f, prev_m_r.y + 12.0f, 11.5f, ctx.pal.text_2);
        flyout_draw_chevron_right(ctx, next_m_r.x + 12.0f, next_m_r.y + 12.0f, 11.5f, ctx.pal.text_2);
        out_controls.push_back({ "nc_prev_m", prev_m_r, false, false, [&state]() { state.view_month_offset -= 1; }, nullptr, nullptr });
        out_controls.push_back({ "nc_next_m", next_m_r, false, false, [&state]() { state.view_month_offset += 1; }, nullptr, nullptr });
        y += 28.0f;

        // Day headers (Sunday highlighted in red)
        const D2D1_COLOR_F red_col = ctx.pal.is_light ? flyout_rgb(0xDC2626) : flyout_rgb(0xF87171);
        const D2D1_COLOR_F red_fill = flyout_rgb(0xEF4444);
        auto is_fixed_holiday = [](int m, int d) -> bool {
            return (m == 1 && d == 1)
                || (m == 5 && d == 1)
                || (m == 6 && d == 1)
                || (m == 8 && d == 17)
                || (m == 12 && d == 25);
        };

        const float col_w = w_inner / 7.0f;
        for (int c = 0; c < 7; ++c) {
            D2D1_COLOR_F hcol = (c == 0) ? red_col : ctx.pal.text_muted;
            flyout_draw_text(ctx, kDayShort[c], D2D1::RectF(x0 + static_cast<float>(c) * col_w, y, x0 + static_cast<float>(c + 1) * col_w, y + 18.0f), 10.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, hcol, DWRITE_TEXT_ALIGNMENT_CENTER);
        }
        y += 20.0f;

        // Date cells
        winrt::com_ptr<ID2D1SolidColorBrush> today_br, red_today_br, hol_dot_br;
        ctx.dc->CreateSolidColorBrush(ctx.pal.accent, today_br.put());
        ctx.dc->CreateSolidColorBrush(red_fill, red_today_br.put());
        ctx.dc->CreateSolidColorBrush(red_col, hol_dot_br.put());
        for (int i = 0; i < total_cells; ++i) {
            int col = i % 7;
            int row = i / 7;
            float cx_cell = x0 + (static_cast<float>(col) + 0.5f) * col_w;
            float cy_cell = y + static_cast<float>(row) * 26.0f + 12.0f;

            int day_num = 1;
            bool in_month = true;
            if (i < first_dow) {
                day_num = prev_dim - first_dow + i + 1;
                in_month = false;
            } else if (i >= first_dow + dim) {
                day_num = i - (first_dow + dim) + 1;
                in_month = false;
            } else {
                day_num = i - first_dow + 1;
            }
            bool is_today = in_month && (view_y == today_y && view_m == today_m && day_num == today_d);
            bool is_holiday = in_month && is_fixed_holiday(view_m, day_num);
            bool is_red_day = (col == 0) || is_holiday;
            if (is_today) {
                ID2D1SolidColorBrush* br = (is_red_day && red_today_br) ? red_today_br.get() : today_br.get();
                if (br) ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx_cell, cy_cell), 12.0f, 12.0f), br);
            } else if (is_holiday && hol_dot_br) {
                ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx_cell, cy_cell + 10.5f), 1.6f, 1.6f), hol_dot_br.get());
            }
            D2D1_COLOR_F tc = is_today
                ? ctx.pal.accent_text
                : (is_red_day ? red_col : (in_month ? ctx.pal.text : ctx.pal.text_muted));
            if (!in_month) tc.a *= 0.45f;
            flyout_draw_text(
                ctx,
                std::to_string(day_num),
                D2D1::RectF(cx_cell - 13.0f, cy_cell - 12.0f, cx_cell + 13.0f, cy_cell + 12.0f),
                11.5f,
                is_today ? DWRITE_FONT_WEIGHT_BOLD : (is_red_day && in_month ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_REGULAR),
                tc,
                DWRITE_TEXT_ALIGNMENT_CENTER
            );
        }
        y += static_cast<float>(grid_rows) * 26.0f + 8.0f;
    }

    // 3. FOCUS SESSION BAR
    const float fb_y = ctx.height - pad - focus_bar_h;
    flyout_draw_separator(ctx, x0, x1, fb_y);
    const float btn_y = fb_y + 8.0f;

    RectF minus_r{ x0, btn_y, 28.0f, 28.0f };
    RectF plus_r{ x0 + 92.0f, btn_y, 28.0f, 28.0f };
    flyout_draw_chip(ctx, D2D1::RectF(minus_r.x, minus_r.y, minus_r.x + 28.0f, minus_r.y + 28.0f), 8.0f, !state.focus_running && ctx.hovered_id == "nc_focus_minus", false);
    flyout_draw_plus_minus(ctx, minus_r.x + 14.0f, btn_y + 14.0f, 11.0f, false, state.focus_running ? ctx.pal.text_muted : ctx.pal.text);
    flyout_draw_chip(ctx, D2D1::RectF(plus_r.x, plus_r.y, plus_r.x + 28.0f, plus_r.y + 28.0f), 8.0f, !state.focus_running && ctx.hovered_id == "nc_focus_plus", false);
    flyout_draw_plus_minus(ctx, plus_r.x + 14.0f, btn_y + 14.0f, 11.0f, true, state.focus_running ? ctx.pal.text_muted : ctx.pal.text);

    char fbuf[20]{};
    if (state.focus_running) {
        int mm = std::max(0, state.focus_seconds_left) / 60;
        int ss = std::max(0, state.focus_seconds_left) % 60;
        std::snprintf(fbuf, sizeof(fbuf), "%02d:%02d", mm, ss);
    } else {
        std::snprintf(fbuf, sizeof(fbuf), "%d %s", state.focus_minutes, tr("mnt", "min"));
    }
    flyout_draw_text(ctx, fbuf, D2D1::RectF(x0 + 32.0f, btn_y, x0 + 88.0f, btn_y + 28.0f), 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);

    const float go_w = state.focus_running ? (is_id_ui() ? 92.0f : 74.0f) : 78.0f;
    RectF go_r{ x1 - go_w, btn_y, go_w, 28.0f };
    bool ghov = (ctx.hovered_id == "nc_focus_go");
    if (state.focus_running) {
        winrt::com_ptr<ID2D1SolidColorBrush> rbr;
        ctx.dc->CreateSolidColorBrush(flyout_rgb(ghov ? 0xb91c1c : 0xdc2626), rbr.put());
        if (rbr) ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(go_r.x, go_r.y, go_r.x + go_r.width, go_r.y + 28.0f), 8.0f, 8.0f), rbr.get());
        winrt::com_ptr<ID2D1SolidColorBrush> wbr;
        ctx.dc->CreateSolidColorBrush(flyout_rgb(0xffffff), wbr.put());
        if (wbr) ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(go_r.x + 12.0f, btn_y + 9.5f, go_r.x + 21.0f, btn_y + 18.5f), 1.5f, 1.5f), wbr.get());
        flyout_draw_text(ctx, tr("Berhenti", "Stop"), D2D1::RectF(go_r.x + 25.0f, btn_y, go_r.x + go_r.width - 6.0f, btn_y + 28.0f), 11.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, flyout_rgb(0xffffff));
    } else {
        flyout_draw_chip(ctx, D2D1::RectF(go_r.x, go_r.y, go_r.x + go_r.width, go_r.y + 28.0f), 8.0f, ghov, false);
        ModuleDrawCtx md{};
        md.dc = ctx.dc;
        md.factory = ctx.factory;
        md.round_stroke = ctx.round_stroke;
        draw_ios_play_pause_glyph(md, go_r.x + 17.0f, btn_y + 14.0f, 9.5f, false, ctx.pal.text);
        flyout_draw_text(ctx, tr("Fokus", "Focus"), D2D1::RectF(go_r.x + 26.0f, btn_y, go_r.x + go_r.width - 6.0f, btn_y + 28.0f), 11.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text);
    }

    if (!state.focus_running) {
        out_controls.push_back({ "nc_focus_minus", minus_r, false, false, [&state]() { state.focus_minutes = std::clamp(state.focus_minutes - 15, 15, 240); state.focus_seconds_left = state.focus_minutes * 60; }, nullptr, nullptr });
        out_controls.push_back({ "nc_focus_plus", plus_r, false, false, [&state]() { state.focus_minutes = std::clamp(state.focus_minutes + 15, 15, 240); state.focus_seconds_left = state.focus_minutes * 60; }, nullptr, nullptr });
    }
    out_controls.push_back({
        "nc_focus_go",
        go_r,
        false,
        false,
        [&state, emit_action]() {
            state.focus_running = !state.focus_running;
            if (state.focus_running) {
                state.focus_seconds_left = state.focus_minutes * 60;
                state.dnd_active = true;
            } else {
                state.dnd_active = false;
            }
            emit_action({ "notificationsCalendar", "toggle_focus_session", "", "", static_cast<double>(state.focus_minutes), state.focus_running, 0, 0 });
        },
        nullptr,
        nullptr,
    });

    return max_scroll;
}

} // namespace gili
