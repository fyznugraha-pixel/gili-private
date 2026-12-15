#include "notch/notch_todo_panel.h"
#include "core/i18n.h"
#include "notch/notch_idle_glyphs.h"
#include "notch/notch_lucide_icons.h"
#include "notch/notch_todo_calendar.h"

#include <Windows.h>
#include <winrt/base.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace gili {

namespace {

constexpr float kPiTodo = 3.14159265358979323846f;

std::wstring utf8_to_wide_td(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return {};
    std::wstring out(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), out.data(), n);
    return out;
}

bool pt_in_td(const D2D1_RECT_F& r, float x, float y) {
    return x >= r.left && x <= r.right && y >= r.top && y <= r.bottom;
}

std::string localize_todo_due_badge(const std::string& raw) {
    if (!is_id_ui()) return raw;
    if (raw == "Today") return "Hari Ini";
    if (raw == "Tomorrow") return "Besok";
    if (raw == "+1h") return "+1j";
    if (raw.size() > 4 && raw.compare(raw.size() - 4, 4, " min") == 0) {
        return raw.substr(0, raw.size() - 4) + " mnt";
    }
    return raw;
}

std::string localize_todo_repeat_badge(const std::string& raw) {
    if (!is_id_ui()) return raw;
    if (raw == "Daily") return "Harian";
    if (raw == "Weekdays") return "Hari Kerja";
    if (raw == "Weekly") return "Mingguan";
    if (raw == "Monthly") return "Bulanan";
    return raw;
}

struct TodoLayoutRects {
    D2D1_RECT_F header_row{};
    D2D1_RECT_F filter_box{};
    D2D1_RECT_F filter_today{};
    D2D1_RECT_F filter_upcoming{};
    D2D1_RECT_F filter_all{};
    D2D1_RECT_F composer{};
    D2D1_RECT_F composer_submit{};
    D2D1_RECT_F composer_cancel{};
    D2D1_RECT_F preset_today{};
    D2D1_RECT_F preset_tomorrow{};
    D2D1_RECT_F preset_none{};
    D2D1_RECT_F preset_cal{};
    D2D1_RECT_F preset_repeat{};
    D2D1_RECT_F list_area{};
};

TodoLayoutRects compute_todo_rects(const D2D1_RECT_F& rc, const NotchTodoState& st) {
    TodoLayoutRects r{};
    float left = rc.left + 12.0f;
    float right = rc.right - 12.0f;
    float top = rc.top + 2.0f;

    r.header_row = D2D1::RectF(left, top, right, top + 24.0f);
    float fw = 186.0f;
    r.filter_box = D2D1::RectF(right - fw, top, right, top + 24.0f);
    float seg_w = (fw - 6.0f) / 3.0f;
    r.filter_today = D2D1::RectF(r.filter_box.left + 2.0f, top + 2.0f, r.filter_box.left + 2.0f + seg_w, top + 22.0f);
    r.filter_upcoming = D2D1::RectF(r.filter_today.right + 1.0f, top + 2.0f, r.filter_today.right + 1.0f + seg_w, top + 22.0f);
    r.filter_all = D2D1::RectF(r.filter_upcoming.right + 1.0f, top + 2.0f, r.filter_box.right - 2.0f, top + 22.0f);

    bool comp_open = (st.composer_open || !st.composer_text.empty());
    float comp_top = r.header_row.bottom + 6.0f;
    float comp_h = comp_open ? 60.0f : 32.0f;
    r.composer = D2D1::RectF(left, comp_top, right, comp_top + comp_h);
    r.composer_submit = D2D1::RectF(r.composer.right - 56.0f, comp_top + 6.0f, r.composer.right - 8.0f, comp_top + 26.0f);
    r.composer_cancel = D2D1::RectF(r.composer_submit.left - 34.0f, comp_top + 6.0f, r.composer_submit.left - 4.0f, comp_top + 26.0f);

    if (comp_open) {
        float py = comp_top + 32.0f;
        r.preset_today = D2D1::RectF(left + 28.0f, py, left + 122.0f, py + 22.0f);
        r.preset_tomorrow = D2D1::RectF(r.preset_today.right + 5.0f, py, r.preset_today.right + 73.0f, py + 22.0f);
        r.preset_none = D2D1::RectF(r.preset_tomorrow.right + 5.0f, py, r.preset_tomorrow.right + 65.0f, py + 22.0f);
        r.preset_cal = D2D1::RectF(r.preset_none.right + 5.0f, py, r.preset_none.right + 87.0f, py + 22.0f);
        r.preset_repeat = D2D1::RectF(r.preset_cal.right + 5.0f, py, r.preset_cal.right + 75.0f, py + 22.0f);
    }

    r.list_area = D2D1::RectF(left, r.composer.bottom + 6.0f, right, rc.bottom - 2.0f);
    return r;
}

std::vector<const NotchTodoItem*> filter_pending_items(const NotchTodoState& st) {
    std::vector<const NotchTodoItem*> out;
    for (const auto& it : st.items) {
        if (it.completed) continue;
        if (st.filter == NotchTodoFilter::Today && it.is_upcoming) continue;
        if (st.filter == NotchTodoFilter::Upcoming && !it.is_upcoming) continue;
        out.push_back(&it);
    }
    return out;
}

std::vector<const NotchTodoItem*> filter_completed_items(const NotchTodoState& st) {
    std::vector<const NotchTodoItem*> out;
    for (const auto& it : st.items) {
        if (it.completed) out.push_back(&it);
    }
    return out;
}

void draw_progress_ring(ID2D1DeviceContext* dc, float cx, float cy, float r, float ratio, bool all_done, bool is_light, float alpha) {
    D2D1_COLOR_F trk = is_light ? D2D1::ColorF(0.816f, 0.835f, 0.867f, alpha) : D2D1::ColorF(0.165f, 0.165f, 0.192f, alpha);
    D2D1_COLOR_F act = all_done ? D2D1::ColorF(0.204f, 0.765f, 0.627f, alpha) : D2D1::ColorF(0.22f, 0.51f, 0.96f, alpha);
    winrt::com_ptr<ID2D1SolidColorBrush> trk_br, act_br;
    dc->CreateSolidColorBrush(trk, trk_br.put());
    dc->CreateSolidColorBrush(act, act_br.put());
    if (trk_br) dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r), trk_br.get(), 2.2f);
    if (!act_br || ratio <= 0.005f) return;
    if (ratio >= 0.995f) {
        dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r), act_br.get(), 2.2f);
        return;
    }
    winrt::com_ptr<ID2D1Factory> factory;
    dc->GetFactory(factory.put());
    winrt::com_ptr<ID2D1PathGeometry> geo;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (!factory || FAILED(factory->CreatePathGeometry(geo.put())) || FAILED(geo->Open(sink.put()))) return;
    float a0 = -kPiTodo * 0.5f;
    float sweep = std::clamp(ratio, 0.0f, 1.0f) * 2.0f * kPiTodo;
    float a1 = a0 + sweep;
    sink->BeginFigure(D2D1::Point2F(cx + r * std::cos(a0), cy + r * std::sin(a0)), D2D1_FIGURE_BEGIN_HOLLOW);
    D2D1_ARC_SEGMENT seg{};
    seg.point = D2D1::Point2F(cx + r * std::cos(a1), cy + r * std::sin(a1));
    seg.size = D2D1::SizeF(r, r);
    seg.sweepDirection = D2D1_SWEEP_DIRECTION_CLOCKWISE;
    seg.arcSize = sweep > kPiTodo ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL;
    sink->AddArc(seg);
    sink->EndFigure(D2D1_FIGURE_END_OPEN);
    sink->Close();
    winrt::com_ptr<ID2D1StrokeStyle> cap;
    factory->CreateStrokeStyle(D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND), nullptr, 0, cap.put());
    dc->DrawGeometry(geo.get(), act_br.get(), 2.2f, cap.get());
}

int64_t local_ymdhms_to_epoch_ms(int year, int month, int day, int hour, int minute) {
    SYSTEMTIME local_st{};
    local_st.wYear = static_cast<WORD>(year);
    local_st.wMonth = static_cast<WORD>(month);
    local_st.wDay = static_cast<WORD>(day);
    local_st.wHour = static_cast<WORD>(hour);
    local_st.wMinute = static_cast<WORD>(minute);
    FILETIME local_ft{}, utc_ft{};
    if (!SystemTimeToFileTime(&local_st, &local_ft)) return 0;
    if (!LocalFileTimeToFileTime(&local_ft, &utc_ft)) return 0;
    ULARGE_INTEGER uli{};
    uli.LowPart = utc_ft.dwLowDateTime;
    uli.HighPart = utc_ft.dwHighDateTime;
    constexpr uint64_t kEpochDiff100ns = 116444736000000000ULL;
    if (uli.QuadPart < kEpochDiff100ns) return 0;
    return static_cast<int64_t>((uli.QuadPart - kEpochDiff100ns) / 10000ULL);
}

int64_t add_days_to_epoch_ms(int64_t base_ms, int days) {
    return base_ms + static_cast<int64_t>(days) * 86400000LL;
}

} // namespace

void populate_demo_todo_state(NotchTodoState& out) {
    out.items = {
        { 1, "Finalize C++ Native Notch Tab 3 parity", false, false, "", "12 min", "21:30", NotchTodoDueStatus::Urgent },
        { 2, "Review Liquid Glass HLSL shader benchmarks", false, false, "Daily", "", "22:00", NotchTodoDueStatus::Upcoming },
        { 3, "Prepare v5.4 release notes & changelog", false, true, "", "Tomorrow", "09:00", NotchTodoDueStatus::Upcoming },
        { 4, "Fix DirectComposition atlas subpixel jitter", true, false, "", "", "", NotchTodoDueStatus::None }
    };
    out.next_id = 10;
}

void todo_add_from_composer(NotchTodoState& st) {
    // Trim whitespace
    size_t a = st.composer_text.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return;
    size_t b = st.composer_text.find_last_not_of(" \t\r\n");
    std::string clean = st.composer_text.substr(a, b - a + 1);

    NotchTodoItem item{};
    item.id = st.next_id++;
    item.text = clean;
    item.completed = false;
    SYSTEMTIME now{};
    GetLocalTime(&now);
    if (st.composer_due_preset == 0) {
        item.is_upcoming = false;
        item.due_time = "20:00";
        item.due_status = NotchTodoDueStatus::Upcoming;
        item.due_at_ms = local_ymdhms_to_epoch_ms(now.wYear, now.wMonth, now.wDay, 20, 0);
    } else if (st.composer_due_preset == 1) {
        item.is_upcoming = true;
        item.due_badge = "Tomorrow";
        item.due_time = "09:00";
        item.due_status = NotchTodoDueStatus::Upcoming;
        item.due_at_ms = add_days_to_epoch_ms(local_ymdhms_to_epoch_ms(now.wYear, now.wMonth, now.wDay, 9, 0), 1);
    } else if (st.composer_due_preset == 3 && !st.composer_custom_time.empty()) {
        item.is_upcoming = st.composer_custom_upcoming;
        item.due_badge = st.composer_custom_badge;
        item.due_time = st.composer_custom_time;
        item.due_status = NotchTodoDueStatus::Upcoming;
        item.due_at_ms = local_ymdhms_to_epoch_ms(
            st.calendar.sel_year, st.calendar.sel_month, st.calendar.sel_day,
            st.calendar.sel_hour, st.calendar.sel_minute
        );
        item.remind_on_time = st.calendar.remind_on_time;
        item.remind_10m = st.calendar.remind_10m;
        item.remind_1h = st.calendar.remind_1h;
    }
    static const char* kRep[4] = { "", "Daily", "Weekdays", "Weekly" };
    item.repeat_badge = kRep[st.composer_repeat % 4];

    st.items.insert(st.items.begin(), std::move(item));
    st.composer_text.clear();
    st.composer_open = false;
    st.composer_due_preset = 0;
    st.composer_repeat = 0;
    st.composer_custom_time.clear();
    st.composer_custom_badge.clear();
    st.composer_custom_upcoming = false;
}

void todo_toggle_item(NotchTodoState& st, int task_id) {
    NotchTodoItem spawned{};
    bool should_spawn = false;
    for (auto& it : st.items) {
        if (it.id == task_id) {
            it.completed = !it.completed;
            if (it.completed && !it.repeat_badge.empty()) {
                spawned = it;
                spawned.id = st.next_id++;
                spawned.completed = false;
                spawned.is_upcoming = true;
                int add_days = 1;
                if (it.repeat_badge == "Weekly") {
                    add_days = 7;
                    spawned.due_badge = "Next wk";
                } else if (it.repeat_badge == "Weekdays") {
                    SYSTEMTIME now{};
                    GetLocalTime(&now);
                    add_days = (now.wDayOfWeek == 5) ? 3 : ((now.wDayOfWeek == 6) ? 2 : 1);
                    spawned.due_badge = (add_days == 1) ? "Tomorrow" : "Mon";
                } else {
                    spawned.due_badge = "Tomorrow";
                }
                if (it.due_at_ms > 0) {
                    spawned.due_at_ms = add_days_to_epoch_ms(it.due_at_ms, add_days);
                }
                should_spawn = true;
            }
            break;
        }
    }
    if (should_spawn) {
        st.items.insert(st.items.begin(), std::move(spawned));
    }
}

void todo_request_delete_item(NotchTodoState& st, int task_id) {
    if (st.armed_delete_id != task_id) {
        st.armed_delete_id = task_id;
        st.armed_delete_until_ms = GetTickCount64() + 3000;
        return;
    }
    st.armed_delete_id = -1;
    st.armed_delete_until_ms = 0;
    st.items.erase(std::remove_if(st.items.begin(), st.items.end(),
        [task_id](const NotchTodoItem& it) { return it.id == task_id; }), st.items.end());
}

void todo_snooze_one_hour(NotchTodoState& st, int task_id) {
    for (auto& it : st.items) {
        if (it.id != task_id) continue;
        int hh = 21, mm = 0;
        if (it.due_time.size() >= 5 && it.due_time[2] == ':') {
            hh = std::atoi(it.due_time.substr(0, 2).c_str());
            mm = std::atoi(it.due_time.substr(3, 2).c_str());
        }
        hh = (hh + 1) % 24;
        char buf[16]{};
        std::snprintf(buf, sizeof(buf), "%02d:%02d", hh, mm);
        it.due_time = buf;
        it.due_badge = "+1h";
        it.due_status = NotchTodoDueStatus::Soon;
        if (it.due_at_ms > 0) {
            it.due_at_ms += 3600000LL;
        }
        break;
    }
}

void todo_open_calendar_for_task(NotchTodoState& st, int task_id) {
    SYSTEMTIME now{};
    GetLocalTime(&now);
    auto& cal = st.calendar;
    cal.open = true;
    cal.target_task_id = task_id;
    cal.view_year = now.wYear;
    cal.view_month = now.wMonth;
    cal.sel_year = now.wYear;
    cal.sel_month = now.wMonth;
    cal.sel_day = now.wDay;
    cal.sel_hour = (now.wHour + 1) % 24;
    cal.sel_minute = 0;
    cal.repeat_idx = 0;
    cal.title = (task_id < 0) ? (st.composer_text.empty() ? tr("Tenggat Tugas Baru", "New Task Deadline") : st.composer_text) : tr("Atur Tenggat", "Set Deadline");

    for (const auto& it : st.items) {
        if (it.id != task_id) continue;
        cal.title = it.text;
        if (it.due_time.size() >= 5 && it.due_time[2] == ':') {
            cal.sel_hour = std::clamp(std::atoi(it.due_time.substr(0, 2).c_str()), 0, 23);
            cal.sel_minute = std::clamp(std::atoi(it.due_time.substr(3, 2).c_str()), 0, 59);
        }
        if (it.repeat_badge == "Daily") cal.repeat_idx = 1;
        else if (it.repeat_badge == "Weekdays") cal.repeat_idx = 2;
        else if (it.repeat_badge == "Weekly") cal.repeat_idx = 3;
        break;
    }
}

void todo_save_calendar(NotchTodoState& st, bool clear_deadline) {
    auto& cal = st.calendar;
    cal.open = false;
    static const char* kRep[4] = { "", "Daily", "Weekdays", "Weekly" };
    char tbuf[16]{};
    std::snprintf(tbuf, sizeof(tbuf), "%02d:%02d", cal.sel_hour, cal.sel_minute);

    SYSTEMTIME now{};
    GetLocalTime(&now);
    const int sel_ymd = cal.sel_year * 10000 + cal.sel_month * 100 + cal.sel_day;
    const int now_ymd = static_cast<int>(now.wYear) * 10000
        + static_cast<int>(now.wMonth) * 100
        + static_cast<int>(now.wDay);
    bool is_future = sel_ymd > now_ymd;

    if (cal.target_task_id < 0) {
        st.composer_due_preset = clear_deadline ? 2 : 3;
        st.composer_repeat = cal.repeat_idx;
        if (clear_deadline) {
            st.composer_custom_time.clear();
            st.composer_custom_badge.clear();
            st.composer_custom_upcoming = false;
        } else {
            st.composer_custom_time = tbuf;
            st.composer_custom_badge = is_future ? (std::to_string(cal.sel_day) + "/" + std::to_string(cal.sel_month)) : "Today";
            st.composer_custom_upcoming = is_future;
        }
        return;
    }
    for (auto& it : st.items) {
        if (it.id != cal.target_task_id) continue;
        if (clear_deadline) {
            it.due_time.clear();
            it.due_badge.clear();
            it.due_status = NotchTodoDueStatus::None;
            it.is_upcoming = false;
            it.repeat_badge.clear();
            it.due_at_ms = 0;
        } else {
            it.due_time = tbuf;
            it.is_upcoming = is_future;
            it.due_badge = is_future ? (std::to_string(cal.sel_day) + "/" + std::to_string(cal.sel_month)) : "Today";
            it.due_status = NotchTodoDueStatus::Upcoming;
            it.repeat_badge = kRep[cal.repeat_idx % 4];
            it.due_at_ms = local_ymdhms_to_epoch_ms(cal.sel_year, cal.sel_month, cal.sel_day, cal.sel_hour, cal.sel_minute);
            it.remind_on_time = cal.remind_on_time;
            it.remind_10m = cal.remind_10m;
            it.remind_1h = cal.remind_1h;
        }
        break;
    }
}

void todo_commit_inline_edit(NotchTodoState& st) {
    if (st.editing_task_id < 0) return;
    size_t a = st.editing_text.find_first_not_of(" \t\r\n");
    if (a != std::string::npos) {
        size_t b = st.editing_text.find_last_not_of(" \t\r\n");
        std::string clean = st.editing_text.substr(a, b - a + 1);
        for (auto& it : st.items) {
            if (it.id == st.editing_task_id) {
                it.text = clean;
                break;
            }
        }
    }
    st.editing_task_id = -1;
    st.editing_text.clear();
}

void draw_notch_todo_panel(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& content_rect,
    const NotchTodoState& st,
    const NotchTodoInteraction& inter,
    bool is_light,
    float alpha
) {
    if (!dc || !dwrite || alpha <= 0.02f) return;
    if (st.calendar.open) {
        draw_notch_todo_calendar_view(dc, dwrite, content_rect, st, inter, is_light, alpha);
        return;
    }
    TodoLayoutRects r = compute_todo_rects(content_rect, st);

    auto pending = filter_pending_items(st);
    auto completed = filter_completed_items(st);
    int total = static_cast<int>(st.items.size());
    int done = static_cast<int>(completed.size());
    float ratio = total > 0 ? static_cast<float>(done) / static_cast<float>(total) : 0.0f;

    D2D1_COLOR_F fg = is_light ? D2D1::ColorF(0.063f, 0.094f, 0.157f, alpha) : D2D1::ColorF(1, 1, 1, alpha);
    D2D1_COLOR_F sub = is_light ? D2D1::ColorF(0.320f, 0.360f, 0.440f, alpha) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.76f * alpha);
    D2D1_COLOR_F blue = D2D1::ColorF(0.22f, 0.51f, 0.96f, alpha);

    // 1) Top Progress Ring + Summary & Filter Segmented Bar
    float hcy = (r.header_row.top + r.header_row.bottom) * 0.5f;
    draw_progress_ring(dc, r.header_row.left + 10.0f, hcy, 7.8f, ratio, (total > 0 && done == total), is_light, alpha);
    std::wstring summary = std::to_wstring(done) + L" / " + std::to_wstring(total) + trw(L" selesai", L" completed");
    draw_notch_text(dc, dwrite, summary, L"Segoe UI", 11.0f, DWRITE_FONT_WEIGHT_MEDIUM,
        D2D1::RectF(r.header_row.left + 26.0f, r.header_row.top, r.filter_box.left - 8.0f, r.header_row.bottom), sub, DWRITE_TEXT_ALIGNMENT_LEADING);

    winrt::com_ptr<ID2D1SolidColorBrush> fbg, fbrd, fact;
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.05f * alpha) : D2D1::ColorF(0.06f, 0.07f, 0.10f, 0.34f * alpha), fbg.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.10f * alpha) : D2D1::ColorF(1, 1, 1, 0.14f * alpha), fbrd.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(1, 1, 1, 0.90f * alpha) : D2D1::ColorF(1, 1, 1, 0.18f * alpha), fact.put());
    if (fbg) dc->FillRoundedRectangle(D2D1::RoundedRect(r.filter_box, 9.0f, 9.0f), fbg.get());
    if (fbrd) dc->DrawRoundedRectangle(D2D1::RoundedRect(r.filter_box, 9.0f, 9.0f), fbrd.get(), 1.0f);

    const D2D1_RECT_F segs[3] = { r.filter_today, r.filter_upcoming, r.filter_all };
    const wchar_t* labels[3] = { trw(L"Hari Ini", L"Today"), trw(L"Mendatang", L"Upcoming"), trw(L"Semua", L"All") };
    const NotchTodoFilter flts[3] = { NotchTodoFilter::Today, NotchTodoFilter::Upcoming, NotchTodoFilter::All };
    for (int i = 0; i < 3; ++i) {
        bool act = (st.filter == flts[i]);
        if (act && fact) dc->FillRoundedRectangle(D2D1::RoundedRect(segs[i], 7.0f, 7.0f), fact.get());
        draw_notch_text(dc, dwrite, labels[i], L"Segoe UI", 10.5f, DWRITE_FONT_WEIGHT_MEDIUM, segs[i], act ? fg : sub);
    }

    // 2) Top Inline Task Composer
    bool comp_open = (st.composer_open || !st.composer_text.empty());
    winrt::com_ptr<ID2D1Factory> factory;
    dc->GetFactory(factory.put());
    winrt::com_ptr<ID2D1SolidColorBrush> cbg, cbrd;
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.035f * alpha) : D2D1::ColorF(0.06f, 0.07f, 0.10f, 0.24f * alpha), cbg.put());
    dc->CreateSolidColorBrush(comp_open ? blue : (is_light ? D2D1::ColorF(0, 0, 0, 0.22f * alpha) : D2D1::ColorF(1, 1, 1, 0.26f * alpha)), cbrd.put());
    if (cbg) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(r.composer, 12.0f, 12.0f), cbg.get());
    }
    if (cbrd) {
        if (comp_open) {
            dc->DrawRoundedRectangle(D2D1::RoundedRect(r.composer, 12.0f, 12.0f), cbrd.get(), 1.5f);
        } else {
            winrt::com_ptr<ID2D1StrokeStyle> dash;
            const float dashes[2] = { 4.0f, 3.0f };
            D2D1_STROKE_STYLE_PROPERTIES ssp = D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_FLAT, D2D1_CAP_STYLE_FLAT, D2D1_CAP_STYLE_FLAT, D2D1_LINE_JOIN_MITER, 10.0f, D2D1_DASH_STYLE_CUSTOM);
            if (factory) factory->CreateStrokeStyle(ssp, dashes, 2, dash.put());
            dc->DrawRoundedRectangle(D2D1::RoundedRect(r.composer, 12.0f, 12.0f), cbrd.get(), 1.0f, dash.get());
        }
    }

    float ccy = r.composer.top + 16.0f;
    draw_lucide_icon(dc, LucideIcon::Plus, r.composer.left + 16.0f, ccy, 15.0f, comp_open ? blue : sub, 2.0f);
    std::wstring input_w = st.composer_text.empty() ? std::wstring(trw(L"Tambah tugas baru...", L"Add a new task...")) : (utf8_to_wide_td(st.composer_text) + (comp_open ? L"|" : L""));
    float input_r = comp_open ? (r.composer_cancel.left - 6.0f) : (r.composer_submit.left - 6.0f);
    draw_notch_text(dc, dwrite, input_w, L"Segoe UI", 12.5f, DWRITE_FONT_WEIGHT_MEDIUM,
        D2D1::RectF(r.composer.left + 30.0f, r.composer.top + 2.0f, input_r, r.composer.top + 30.0f),
        st.composer_text.empty() ? sub : fg, DWRITE_TEXT_ALIGNMENT_LEADING);

    auto draw_key_chip = [&](const D2D1_RECT_F& crc, const std::wstring& txt, bool with_enter_ic) {
        winrt::com_ptr<ID2D1SolidColorBrush> bg, brd;
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.04f * alpha) : D2D1::ColorF(1, 1, 1, 0.05f * alpha), bg.put());
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.15f * alpha) : D2D1::ColorF(1, 1, 1, 0.18f * alpha), brd.put());
        if (bg) dc->FillRoundedRectangle(D2D1::RoundedRect(crc, 6.0f, 6.0f), bg.get());
        if (brd) dc->DrawRoundedRectangle(D2D1::RoundedRect(crc, 6.0f, 6.0f), brd.get(), 1.0f);
        if (with_enter_ic) {
            draw_lucide_icon(dc, LucideIcon::CornerDownLeft, crc.left + 10.0f, (crc.top + crc.bottom) * 0.5f, 9.5f, sub, 2.0f);
            draw_notch_text(dc, dwrite, txt, L"Segoe UI", 9.5f, DWRITE_FONT_WEIGHT_MEDIUM,
                D2D1::RectF(crc.left + 16.0f, crc.top, crc.right - 4.0f, crc.bottom), fg);
        } else {
            draw_notch_text(dc, dwrite, txt, L"Segoe UI", 9.5f, DWRITE_FONT_WEIGHT_MEDIUM, crc, fg);
        }
    };
    if (comp_open) draw_key_chip(r.composer_cancel, L"Esc", false);
    draw_key_chip(r.composer_submit, L"Enter", true);

    if (comp_open) {
        auto draw_preset = [&](const D2D1_RECT_F& prc, const std::wstring& txt, bool act, bool with_ic, LucideIcon ic) {
            winrt::com_ptr<ID2D1SolidColorBrush> bg, brd;
            D2D1_COLOR_F idle_bg = is_light ? D2D1::ColorF(0, 0, 0, 0.04f * alpha) : D2D1::ColorF(1, 1, 1, 0.06f * alpha);
            D2D1_COLOR_F idle_brd = is_light ? D2D1::ColorF(0, 0, 0, 0.14f * alpha) : D2D1::ColorF(1, 1, 1, 0.16f * alpha);
            dc->CreateSolidColorBrush(act ? D2D1::ColorF(0.22f, 0.51f, 0.96f, 0.16f * alpha) : idle_bg, bg.put());
            dc->CreateSolidColorBrush(act ? blue : idle_brd, brd.put());
            if (bg) dc->FillRoundedRectangle(D2D1::RoundedRect(prc, 11.0f, 11.0f), bg.get());
            if (brd) dc->DrawRoundedRectangle(D2D1::RoundedRect(prc, 11.0f, 11.0f), brd.get(), 1.0f);
            D2D1_COLOR_F tc = act ? (is_light ? blue : D2D1::ColorF(0.553f, 0.722f, 1.0f, alpha)) : sub;
            if (with_ic) {
                draw_lucide_icon(dc, ic, prc.left + 12.0f, (prc.top + prc.bottom) * 0.5f, 10.0f, tc, 2.0f);
                draw_notch_text(dc, dwrite, txt, L"Segoe UI", 10.5f, DWRITE_FONT_WEIGHT_MEDIUM,
                    D2D1::RectF(prc.left + 20.0f, prc.top, prc.right - 6.0f, prc.bottom), tc, DWRITE_TEXT_ALIGNMENT_LEADING);
            } else {
                draw_notch_text(dc, dwrite, txt, L"Segoe UI", 10.5f, DWRITE_FONT_WEIGHT_MEDIUM, prc, tc);
            }
        };
        draw_preset(r.preset_today, trw(L"Hari Ini, 20:00", L"Today, 20:00"), st.composer_due_preset == 0, true, LucideIcon::Bell);
        draw_preset(r.preset_tomorrow, trw(L"Besok", L"Tomorrow"), st.composer_due_preset == 1, false, LucideIcon::Bell);
        draw_preset(r.preset_none, trw(L"Tanpa Jam", L"No Time"), st.composer_due_preset == 2, false, LucideIcon::Bell);
        draw_preset(r.preset_cal, trw(L"Atur Jam", L"Pick Time"), st.composer_due_preset == 3, true, LucideIcon::Calendar);
        static const wchar_t* kRepWId[4] = { L"Ulangi", L"Harian", L"Sen-Jum", L"Mingguan" };
        static const wchar_t* kRepWEn[4] = { L"Repeat", L"Daily", L"Weekdays", L"Weekly" };
        draw_preset(r.preset_repeat, (is_id_ui() ? kRepWId : kRepWEn)[st.composer_repeat % 4], st.composer_repeat > 0, true, LucideIcon::Repeat);
    }

    // 3) Scrollable Task List
    dc->PushAxisAlignedClip(r.list_area, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    float y = r.list_area.top - st.scroll_y;

    for (const auto* task : pending) {
        D2D1_RECT_F row = D2D1::RectF(r.list_area.left, y, r.list_area.right, y + 34.0f);
        bool row_hov = (inter.hovered_task_id == task->id);
        winrt::com_ptr<ID2D1SolidColorBrush> rbg, rbrd, chk_brd;
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, (row_hov ? 0.06f : 0.04f) * alpha)
            : D2D1::ColorF(0.06f, 0.07f, 0.10f, (row_hov ? 0.48f : 0.34f) * alpha), rbg.put());
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.10f * alpha) : D2D1::ColorF(1, 1, 1, (row_hov ? 0.22f : 0.14f) * alpha), rbrd.put());
        dc->CreateSolidColorBrush((row_hov && inter.hovered == NotchTodoHitZone::TaskCheckbox) ? blue : D2D1::ColorF(1, 1, 1, 0.48f * alpha), chk_brd.put());

        if (rbg) dc->FillRoundedRectangle(D2D1::RoundedRect(row, 12.0f, 12.0f), rbg.get());
        if (rbrd) dc->DrawRoundedRectangle(D2D1::RoundedRect(row, 12.0f, 12.0f), rbrd.get(), 1.0f);

        float cy = (row.top + row.bottom) * 0.5f;
        if (chk_brd) dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(row.left + 19.0f, cy), 8.5f, 8.5f), chk_brd.get(), 1.5f);

        // Right-side elements (Due Time + Due Badge + Hover Actions + Repeat Badge)
        float right_cursor = row.right - 10.0f;

        if (!task->due_time.empty()) {
            draw_notch_text(dc, dwrite, utf8_to_wide_td(task->due_time), L"Segoe UI", 11.0f, DWRITE_FONT_WEIGHT_NORMAL,
                D2D1::RectF(right_cursor - 36.0f, row.top, right_cursor, row.bottom), sub, DWRITE_TEXT_ALIGNMENT_TRAILING);
            right_cursor -= 42.0f;
        }
        if (!task->due_badge.empty()) {
            std::wstring bw_txt = utf8_to_wide_td(localize_todo_due_badge(task->due_badge));
            float bw = measure_dwrite_text_width(dwrite, bw_txt, L"Segoe UI", 10.5f, DWRITE_FONT_WEIGHT_MEDIUM) + 14.0f;
            D2D1_RECT_F brc = D2D1::RectF(right_cursor - bw, cy - 10.0f, right_cursor, cy + 10.0f);
            D2D1_COLOR_F bbg = D2D1::ColorF(1, 1, 1, 0.10f * alpha);
            D2D1_COLOR_F bfg = D2D1::ColorF(0.83f, 0.83f, 0.85f, alpha);
            if (task->due_status == NotchTodoDueStatus::Overdue || task->due_status == NotchTodoDueStatus::Urgent) {
                bbg = D2D1::ColorF(1.0f, 0.42f, 0.353f, 0.15f * alpha);
                bfg = D2D1::ColorF(1.0f, 0.608f, 0.561f, alpha);
            } else if (task->due_status == NotchTodoDueStatus::Soon) {
                bbg = D2D1::ColorF(0.984f, 0.749f, 0.141f, 0.15f * alpha);
                bfg = D2D1::ColorF(0.988f, 0.827f, 0.302f, alpha);
            }
            winrt::com_ptr<ID2D1SolidColorBrush> bb;
            if (SUCCEEDED(dc->CreateSolidColorBrush(bbg, bb.put()))) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(brc, 8.0f, 8.0f), bb.get());
            }
            draw_notch_text(dc, dwrite, bw_txt, L"Segoe UI", 10.5f, DWRITE_FONT_WEIGHT_MEDIUM, brc, bfg);
            right_cursor -= (bw + 6.0f);
        }

        if (row_hov) {
            // All 5 hover quick actions matching TodoListPanel.tsx: [Timer] [Bell] [Clock] [Pencil] [Trash2]
            bool armed = (st.armed_delete_id == task->id);
            auto draw_act = [&](float rx, LucideIcon ic, D2D1_COLOR_F bg_c, D2D1_COLOR_F ic_c) {
                D2D1_RECT_F arc = D2D1::RectF(rx - 22.0f, cy - 11.0f, rx, cy + 11.0f);
                winrt::com_ptr<ID2D1SolidColorBrush> b;
                if (SUCCEEDED(dc->CreateSolidColorBrush(bg_c, b.put()))) {
                    dc->FillRoundedRectangle(D2D1::RoundedRect(arc, 7.0f, 7.0f), b.get());
                }
                draw_lucide_icon(dc, ic, rx - 11.0f, cy, 11.5f, ic_c, 2.0f);
            };
            D2D1_COLOR_F act_bg = D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.14f * alpha);
            D2D1_COLOR_F act_fg = D2D1::ColorF(0.83f, 0.83f, 0.85f, alpha);
            draw_act(right_cursor, LucideIcon::Trash2,
                armed ? D2D1::ColorF(0.863f, 0.149f, 0.149f, alpha) : act_bg,
                armed ? D2D1::ColorF(1, 1, 1, alpha) : D2D1::ColorF(1.0f, 0.608f, 0.561f, alpha));
            right_cursor -= 25.0f;
            draw_act(right_cursor, LucideIcon::Pencil, act_bg, act_fg);
            right_cursor -= 25.0f;
            draw_act(right_cursor, LucideIcon::Clock, act_bg, act_fg);
            right_cursor -= 25.0f;
            draw_act(right_cursor, LucideIcon::Bell, act_bg, D2D1::ColorF(0.553f, 0.722f, 1.0f, alpha));
            right_cursor -= 25.0f;
            draw_act(right_cursor, LucideIcon::Timer, act_bg, D2D1::ColorF(1.0f, 0.608f, 0.561f, alpha));
            right_cursor -= 27.0f;
        }

        if (!task->repeat_badge.empty()) {
            std::wstring rep_w = utf8_to_wide_td(localize_todo_repeat_badge(task->repeat_badge));
            float rw = measure_dwrite_text_width(dwrite, rep_w, L"Segoe UI", 10.0f, DWRITE_FONT_WEIGHT_MEDIUM) + 24.0f;
            D2D1_RECT_F rrc = D2D1::RectF(right_cursor - rw, cy - 9.5f, right_cursor, cy + 9.5f);
            winrt::com_ptr<ID2D1SolidColorBrush> rb;
            if (SUCCEEDED(dc->CreateSolidColorBrush(D2D1::ColorF(0.22f, 0.51f, 0.96f, 0.15f * alpha), rb.put()))) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(rrc, 8.0f, 8.0f), rb.get());
            }
            D2D1_COLOR_F rfg = D2D1::ColorF(0.553f, 0.722f, 1.0f, alpha);
            draw_lucide_icon(dc, LucideIcon::Repeat, rrc.left + 10.0f, cy, 10.0f, rfg, 2.2f);
            draw_notch_text(dc, dwrite, rep_w, L"Segoe UI", 10.0f, DWRITE_FONT_WEIGHT_MEDIUM,
                D2D1::RectF(rrc.left + 18.0f, rrc.top, rrc.right - 4.0f, rrc.bottom), rfg, DWRITE_TEXT_ALIGNMENT_LEADING);
            right_cursor -= (rw + 6.0f);
        }

        if (st.editing_task_id == task->id) {
            D2D1_RECT_F ed_rc = D2D1::RectF(row.left + 36.0f, row.top, std::max(row.left + 80.0f, right_cursor), row.bottom);
            draw_notch_text(dc, dwrite, utf8_to_wide_td(st.editing_text) + L"|", L"Segoe UI", 12.5f, DWRITE_FONT_WEIGHT_MEDIUM, ed_rc, fg, DWRITE_TEXT_ALIGNMENT_LEADING);
            winrt::com_ptr<ID2D1SolidColorBrush> uline;
            if (SUCCEEDED(dc->CreateSolidColorBrush(blue, uline.put()))) {
                dc->DrawLine(D2D1::Point2F(ed_rc.left, row.bottom - 5.0f), D2D1::Point2F(ed_rc.right - 4.0f, row.bottom - 5.0f), uline.get(), 1.5f);
            }
        } else {
            draw_notch_text(dc, dwrite, utf8_to_wide_td(task->text), L"Segoe UI", 12.5f, DWRITE_FONT_WEIGHT_MEDIUM,
                D2D1::RectF(row.left + 36.0f, row.top, std::max(row.left + 60.0f, right_cursor), row.bottom), fg, DWRITE_TEXT_ALIGNMENT_LEADING);
        }
        y += 38.0f;
    }

    // Empty / All-Done state when no pending tasks match current filter
    if (pending.empty()) {
        float empty_h = completed.empty() ? std::max(46.0f, r.list_area.bottom - y) : 44.0f;
        D2D1_RECT_F erc = D2D1::RectF(r.list_area.left, y, r.list_area.right, y + empty_h);
        float ecy = (erc.top + erc.bottom) * 0.5f;
        bool all_done = !completed.empty();
        draw_lucide_icon(dc, all_done ? LucideIcon::Check : LucideIcon::ListTodo,
            (erc.left + erc.right) * 0.5f - (all_done ? 52.0f : 44.0f), ecy, 13.0f,
            all_done ? D2D1::ColorF(0.20f, 0.83f, 0.60f, alpha) : sub, 2.2f);
        draw_notch_text(dc, dwrite, all_done ? trw(L"Semua beres!", L"All caught up!") : trw(L"Belum ada tugas", L"No tasks here yet"),
            L"Segoe UI", 12.0f, DWRITE_FONT_WEIGHT_MEDIUM,
            D2D1::RectF(erc.left + 16.0f, erc.top, erc.right, erc.bottom), sub, DWRITE_TEXT_ALIGNMENT_CENTER);
        y += empty_h;
    }

    // 4) Collapsible Completed Section
    if (!completed.empty()) {
        y += 2.0f;
        D2D1_RECT_F chdr = D2D1::RectF(r.list_area.left, y, r.list_area.left + 130.0f, y + 22.0f);
        float ccy2 = (chdr.top + chdr.bottom) * 0.5f;
        draw_lucide_icon(dc, st.show_completed ? LucideIcon::ChevronDown : LucideIcon::ChevronRight, chdr.left + 8.0f, ccy2, 12.0f, sub, 2.0f);
        std::wstring clbl = std::wstring(trw(L"Selesai (", L"Completed (")) + std::to_wstring(completed.size()) + L")";
        draw_notch_text(dc, dwrite, clbl, L"Segoe UI", 11.0f, DWRITE_FONT_WEIGHT_MEDIUM,
            D2D1::RectF(chdr.left + 18.0f, chdr.top, chdr.right, chdr.bottom), sub, DWRITE_TEXT_ALIGNMENT_LEADING);
        y += 26.0f;

        if (st.show_completed) {
            for (const auto* task : completed) {
                D2D1_RECT_F row = D2D1::RectF(r.list_area.left, y, r.list_area.right, y + 32.0f);
                bool crow_hov = (inter.hovered_task_id == task->id);
                winrt::com_ptr<ID2D1SolidColorBrush> rbg, cfill, strike_br;
                dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, (crow_hov ? 0.055f : 0.03f) * alpha) : D2D1::ColorF(1, 1, 1, (crow_hov ? 0.05f : 0.025f) * alpha), rbg.put());
                dc->CreateSolidColorBrush(blue, cfill.put());
                dc->CreateSolidColorBrush(sub, strike_br.put());
                if (rbg) dc->FillRoundedRectangle(D2D1::RoundedRect(row, 11.0f, 11.0f), rbg.get());
                float cy = (row.top + row.bottom) * 0.5f;
                if (cfill) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(row.left + 18.0f, cy), 8.2f, 8.2f), cfill.get());
                draw_lucide_icon(dc, LucideIcon::Check, row.left + 18.0f, cy, 10.0f, D2D1::ColorF(1, 1, 1, alpha), 3.0f);

                std::wstring tw = utf8_to_wide_td(task->text);
                float tw_w = std::min(row.right - row.left - 72.0f, measure_dwrite_text_width(dwrite, tw, L"Segoe UI", 12.0f, DWRITE_FONT_WEIGHT_NORMAL));
                draw_notch_text(dc, dwrite, tw, L"Segoe UI", 12.0f, DWRITE_FONT_WEIGHT_NORMAL,
                    D2D1::RectF(row.left + 34.0f, row.top, row.right - 38.0f, row.bottom), sub, DWRITE_TEXT_ALIGNMENT_LEADING);
                if (strike_br) {
                    dc->DrawLine(D2D1::Point2F(row.left + 34.0f, cy), D2D1::Point2F(row.left + 34.0f + tw_w, cy), strike_br.get(), 1.0f);
                }
                if (crow_hov || st.armed_delete_id == task->id) {
                    bool armed = (st.armed_delete_id == task->id);
                    D2D1_RECT_F drc = D2D1::RectF(row.right - 30.0f, cy - 11.0f, row.right - 8.0f, cy + 11.0f);
                    winrt::com_ptr<ID2D1SolidColorBrush> db;
                    D2D1_COLOR_F dbc = armed
                        ? D2D1::ColorF(0.863f, 0.149f, 0.149f, alpha)
                        : (is_light ? D2D1::ColorF(0, 0, 0, 0.07f * alpha) : D2D1::ColorF(1, 1, 1, 0.08f * alpha));
                    if (SUCCEEDED(dc->CreateSolidColorBrush(dbc, db.put())) && db) {
                        dc->FillRoundedRectangle(D2D1::RoundedRect(drc, 7.0f, 7.0f), db.get());
                    }
                    draw_lucide_icon(dc, LucideIcon::Trash2, row.right - 19.0f, cy, 11.0f,
                        armed ? D2D1::ColorF(1, 1, 1, alpha) : D2D1::ColorF(1.0f, 0.608f, 0.561f, alpha), 2.0f);
                }
                y += 36.0f;
            }
        }
    }

    dc->PopAxisAlignedClip();
}

NotchTodoHitResult hit_test_notch_todo_panel(
    const D2D1_RECT_F& content_rect,
    const NotchTodoState& st,
    float x_dip,
    float y_dip
) {
    if (st.calendar.open) {
        return hit_test_notch_todo_calendar_view(content_rect, st, x_dip, y_dip);
    }
    TodoLayoutRects r = compute_todo_rects(content_rect, st);
    NotchTodoHitResult res{};
    if (pt_in_td(r.filter_today, x_dip, y_dip)) { res.zone = NotchTodoHitZone::FilterToday; return res; }
    if (pt_in_td(r.filter_upcoming, x_dip, y_dip)) { res.zone = NotchTodoHitZone::FilterUpcoming; return res; }
    if (pt_in_td(r.filter_all, x_dip, y_dip)) { res.zone = NotchTodoHitZone::FilterAll; return res; }

    bool comp_open = (st.composer_open || !st.composer_text.empty());
    if (pt_in_td(r.composer_submit, x_dip, y_dip)) { res.zone = NotchTodoHitZone::ComposerSubmit; return res; }
    if (comp_open && pt_in_td(r.composer_cancel, x_dip, y_dip)) { res.zone = NotchTodoHitZone::ComposerCancel; return res; }
    if (comp_open && pt_in_td(r.preset_today, x_dip, y_dip)) { res.zone = NotchTodoHitZone::ComposerPresetToday; return res; }
    if (comp_open && pt_in_td(r.preset_tomorrow, x_dip, y_dip)) { res.zone = NotchTodoHitZone::ComposerPresetTomorrow; return res; }
    if (comp_open && pt_in_td(r.preset_none, x_dip, y_dip)) { res.zone = NotchTodoHitZone::ComposerPresetNone; return res; }
    if (comp_open && pt_in_td(r.preset_cal, x_dip, y_dip)) { res.zone = NotchTodoHitZone::ComposerPresetCalendar; return res; }
    if (comp_open && pt_in_td(r.preset_repeat, x_dip, y_dip)) { res.zone = NotchTodoHitZone::ComposerPresetRepeat; return res; }
    if (pt_in_td(r.composer, x_dip, y_dip)) { res.zone = NotchTodoHitZone::ComposerBox; return res; }

    if (pt_in_td(r.list_area, x_dip, y_dip)) {
        auto pending = filter_pending_items(st);
        auto completed = filter_completed_items(st);
        float y = r.list_area.top - st.scroll_y;
        for (const auto* task : pending) {
            D2D1_RECT_F row = D2D1::RectF(r.list_area.left, y, r.list_area.right, y + 34.0f);
            if (pt_in_td(row, x_dip, y_dip)) {
                res.task_id = task->id;
                if (x_dip <= row.left + 34.0f) {
                    res.zone = NotchTodoHitZone::TaskCheckbox;
                    return res;
                }
                float rc_x = row.right - 10.0f;
                float due_left = rc_x;
                if (!task->due_time.empty()) due_left -= 42.0f;
                if (!task->due_badge.empty()) due_left -= 64.0f;
                if (due_left < rc_x && x_dip >= due_left) {
                    res.zone = NotchTodoHitZone::TaskDueBadge;
                    return res;
                }
                // All 5 hover buttons left-to-right: [Timer] [Bell] [Clock] [Pencil] [Trash2]
                if (x_dip >= due_left - 22.0f && x_dip <= due_left) { res.zone = NotchTodoHitZone::TaskDeleteBtn; return res; }
                if (x_dip >= due_left - 47.0f && x_dip <= due_left - 25.0f) { res.zone = NotchTodoHitZone::TaskEditBtn; return res; }
                if (x_dip >= due_left - 72.0f && x_dip <= due_left - 50.0f) { res.zone = NotchTodoHitZone::TaskSnoozeBtn; return res; }
                if (x_dip >= due_left - 97.0f && x_dip <= due_left - 75.0f) { res.zone = NotchTodoHitZone::TaskReminderBtn; return res; }
                if (x_dip >= due_left - 122.0f && x_dip <= due_left - 100.0f) { res.zone = NotchTodoHitZone::TaskPomodoroBtn; return res; }
                res.zone = NotchTodoHitZone::TaskRow;
                return res;
            }
            y += 38.0f;
        }
        if (pending.empty() && !completed.empty()) {
            y += 44.0f;
        }
        if (!completed.empty()) {
            y += 2.0f;
            D2D1_RECT_F chdr = D2D1::RectF(r.list_area.left, y, r.list_area.left + 130.0f, y + 22.0f);
            if (pt_in_td(chdr, x_dip, y_dip)) { res.zone = NotchTodoHitZone::CompletedHeader; return res; }
            y += 26.0f;
            if (st.show_completed) {
                for (const auto* task : completed) {
                    D2D1_RECT_F row = D2D1::RectF(r.list_area.left, y, r.list_area.right, y + 32.0f);
                    if (pt_in_td(row, x_dip, y_dip)) {
                        res.task_id = task->id;
                        if (x_dip >= row.right - 32.0f) {
                            res.zone = NotchTodoHitZone::TaskDeleteBtn;
                            return res;
                        }
                        res.zone = NotchTodoHitZone::TaskCheckbox;
                        return res;
                    }
                    y += 36.0f;
                }
            }
        }
    }
    return res;
}

} // namespace gili
