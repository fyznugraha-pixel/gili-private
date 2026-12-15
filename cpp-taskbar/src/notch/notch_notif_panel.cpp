#include "notch/notch_notif_panel.h"
#include "core/i18n.h"
#include "notch/notch_app_logos.h"
#include "notch/notch_idle_glyphs.h"
#include "notch/notch_lucide_icons.h"

#include <Windows.h>
#include <algorithm>
#include <unordered_map>
#include <winrt/base.h>

namespace gili {
namespace {

bool pt_in_rect(const D2D1_RECT_F& r, float x, float y) {
    return x >= r.left && x <= r.right && y >= r.top && y <= r.bottom;
}

std::wstring to_wide(const std::string& s) {
    if (s.empty()) return {};
    int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    if (len <= 0) return {};
    std::wstring out(static_cast<size_t>(len), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), out.data(), len);
    return out;
}

void draw_notif_text(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const std::wstring& text,
    float font_size,
    DWRITE_FONT_WEIGHT weight,
    const D2D1_RECT_F& rect,
    D2D1_COLOR_F color,
    DWRITE_TEXT_ALIGNMENT align = DWRITE_TEXT_ALIGNMENT_LEADING
) {
    if (!dc || !dwrite || text.empty()) return;
    float scaled_size = (font_size >= 9.0f) ? (font_size * notch_get_global_font_scale()) : font_size;
    winrt::com_ptr<IDWriteTextFormat> fmt;
    if (FAILED(dwrite->CreateTextFormat(L"Segoe UI", nullptr, weight, DWRITE_FONT_STYLE_NORMAL,
            DWRITE_FONT_STRETCH_NORMAL, scaled_size, L"en-us", fmt.put()))) return;
    fmt->SetTextAlignment(align);
    fmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    DWRITE_TRIMMING trim{ DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0 };
    winrt::com_ptr<IDWriteInlineObject> ell;
    if (SUCCEEDED(dwrite->CreateEllipsisTrimmingSign(fmt.get(), ell.put()))) {
        fmt->SetTrimming(&trim, ell.get());
    }
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (SUCCEEDED(dc->CreateSolidColorBrush(color, br.put()))) {
        dc->DrawText(text.c_str(), static_cast<UINT32>(text.size()), fmt.get(), rect, br.get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
    }
}

struct AppSummary {
    std::string name;
    std::string aumid;
    std::string letter;
    D2D1_COLOR_F color{ 0.22f, 0.51f, 0.96f, 1.0f };
    int count = 0;
};

std::vector<AppSummary> compute_per_app_list(const NotchNotifState& st) {
    std::vector<AppSummary> out;
    std::unordered_map<std::string, size_t> idx_map;
    for (const auto& it : st.items) {
        auto found = idx_map.find(it.app_name);
        if (found == idx_map.end()) {
            idx_map[it.app_name] = out.size();
            out.push_back({ it.app_name, it.aumid, it.badge_letter, it.app_color, 1 });
        } else {
            out[found->second].count += 1;
            if (out[found->second].aumid.empty() && !it.aumid.empty()) {
                out[found->second].aumid = it.aumid;
            }
        }
    }
    for (const auto& m : st.muted_apps) {
        if (idx_map.find(m) == idx_map.end()) {
            std::string let = m.empty() ? "A" : m.substr(0, 1);
            out.push_back({ m, "", let, D2D1::ColorF(0.45f, 0.45f, 0.52f, 1.0f), 0 });
        }
    }
    return out;
}

std::vector<const NotchNotifItem*> compute_filtered(const NotchNotifState& st) {
    std::vector<const NotchNotifItem*> out;
    for (const auto& it : st.items) {
        if (!st.filter_app.empty() && it.app_name != st.filter_app) continue;
        if (st.filter_category == NotchNotifCategory::Unread && it.read) continue;
        if (st.filter_category == NotchNotifCategory::Reminder && it.category != NotchNotifCategory::Reminder) continue;
        if (st.filter_category == NotchNotifCategory::Message && it.category != NotchNotifCategory::Message) continue;
        if (st.filter_category == NotchNotifCategory::System && it.category != NotchNotifCategory::System) continue;
        out.push_back(&it);
    }
    return out;
}

struct NotifRects {
    D2D1_RECT_F pill_all{};
    D2D1_RECT_F pill_unread{};
    D2D1_RECT_F pill_reminder{};
    D2D1_RECT_F pill_message{};
    D2D1_RECT_F pill_system{};
    D2D1_RECT_F pill_app_chip{};
    D2D1_RECT_F btn_mark_read{};
    D2D1_RECT_F btn_clear_all{};
    D2D1_RECT_F list_area{};
    D2D1_RECT_F dnd_card{};
    D2D1_RECT_F per_app_card{};
    D2D1_RECT_F per_app_reset{};
};

NotifRects compute_notif_rects(const D2D1_RECT_F& cr, const NotchNotifState& st) {
    NotifRects r{};
    float l = cr.left + 22.0f;
    float rt = cr.right - 22.0f;
    float ty = cr.top + 2.0f;
    float ph = 22.0f;

    float x = l;
    float all_w = is_id_ui() ? 62.0f : 52.0f;
    r.pill_all = D2D1::RectF(x, ty, x + all_w, ty + ph); x += all_w + 5.0f;
    int unread = notif_unread_count(st);
    float uw = (unread > 0) ? 76.0f : 60.0f;
    r.pill_unread = D2D1::RectF(x, ty, x + uw, ty + ph); x += uw + 5.0f;
    r.pill_reminder = D2D1::RectF(x, ty, x + 78.0f, ty + ph); x += 83.0f;
    float msg_w = is_id_ui() ? 58.0f : 72.0f;
    r.pill_message = D2D1::RectF(x, ty, x + msg_w, ty + ph); x += msg_w + 5.0f;
    r.pill_system = D2D1::RectF(x, ty, x + 62.0f, ty + ph); x += 67.0f;
    if (!st.filter_app.empty()) {
        r.pill_app_chip = D2D1::RectF(x, ty, std::min(x + 86.0f, rt - 118.0f), ty + ph);
    }

    r.btn_clear_all = D2D1::RectF(rt - 24.0f, ty, rt, ty + 24.0f);
    if (unread > 0) {
        float mr_w = is_id_ui() ? 94.0f : 84.0f;
        r.btn_mark_read = D2D1::RectF(r.btn_clear_all.left - mr_w, ty, r.btn_clear_all.left - 6.0f, ty + 24.0f);
    }

    float body_top = ty + ph + 9.0f;
    float body_bot = cr.bottom - 3.0f;
    float right_w = 192.0f;
    r.list_area = D2D1::RectF(l, body_top, rt - right_w - 14.0f, body_bot);
    float rx = rt - right_w;
    r.dnd_card = D2D1::RectF(rx, body_top, rt, body_top + 46.0f);
    r.per_app_card = D2D1::RectF(rx, r.dnd_card.bottom + 8.0f, rt, body_bot);
    r.per_app_reset = D2D1::RectF(r.per_app_card.right - 44.0f, r.per_app_card.top + 6.0f, r.per_app_card.right - 10.0f, r.per_app_card.top + 20.0f);
    return r;
}

} // namespace

void populate_demo_notif_state(NotchNotifState& st) {
    st.items = {
        { 1, "WhatsApp", "W", D2D1::ColorF(0.145f, 0.827f, 0.400f, 1.0f),
          "Raka Pratama", "Bro, build C++ native notch udah masuk Tab 8 nih?", "09:01", "TODAY", NotchNotifCategory::Message, false },
        { 2, "Reminders", "R", D2D1::ColorF(0.961f, 0.620f, 0.043f, 1.0f),
          "To-Do Deadline", "Finalize C++ Native Notch Tab 8 parity due soon", "08:45", "TODAY", NotchNotifCategory::Reminder, false },
        { 3, "Discord", "D", D2D1::ColorF(0.345f, 0.396f, 0.949f, 1.0f),
          "#gili-dev", "DirectComposition 144Hz benchmark passed 0 drops", "08:12", "TODAY", NotchNotifCategory::Message, true },
        { 4, "System", "S", D2D1::ColorF(0.220f, 0.510f, 0.965f, 1.0f),
          "Gili OS", "Liquid Glass shader cache updated cleanly", "22:30", "YESTERDAY", NotchNotifCategory::System, true }
    };
    st.muted_apps.clear();
    st.filter_category = NotchNotifCategory::All;
    st.filter_app.clear();
    st.list_scroll_y = 0.0f;
}

int notif_unread_count(const NotchNotifState& st) {
    int c = 0;
    for (const auto& it : st.items) if (!it.read) ++c;
    return c;
}

void notif_mark_read(NotchNotifState& st, int item_id) {
    for (auto& it : st.items) {
        if (it.id == item_id) { it.read = true; break; }
    }
}

void notif_mark_all_read(NotchNotifState& st) {
    for (auto& it : st.items) it.read = true;
}

void notif_delete_item(NotchNotifState& st, int item_id) {
    st.items.erase(std::remove_if(st.items.begin(), st.items.end(),
        [item_id](const NotchNotifItem& it) { return it.id == item_id; }), st.items.end());
}

bool notif_is_app_muted(const NotchNotifState& st, const std::string& app_name) {
    return std::find(st.muted_apps.begin(), st.muted_apps.end(), app_name) != st.muted_apps.end();
}

void notif_toggle_mute_app(NotchNotifState& st, const std::string& app_name) {
    auto it = std::find(st.muted_apps.begin(), st.muted_apps.end(), app_name);
    if (it != st.muted_apps.end()) st.muted_apps.erase(it);
    else st.muted_apps.push_back(app_name);
}

void draw_notch_notif_panel(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& content_rect,
    const NotchNotifState& st,
    const NotchNotifInteraction& inter,
    bool is_light,
    float alpha
) {
    if (!dc || !dwrite || alpha <= 0.02f) return;

    NotifRects rc = compute_notif_rects(content_rect, st);
    D2D1_COLOR_F fg = is_light ? D2D1::ColorF(0.08f, 0.10f, 0.14f, alpha) : D2D1::ColorF(1, 1, 1, alpha);
    D2D1_COLOR_F sub = is_light ? D2D1::ColorF(0.32f, 0.36f, 0.44f, 0.85f * alpha) : D2D1::ColorF(1, 1, 1, 0.50f * alpha);
    D2D1_COLOR_F blue_act = D2D1::ColorF(0.145f, 0.388f, 0.922f, alpha); // #2563EB
    D2D1_COLOR_F blue_dot = D2D1::ColorF(0.231f, 0.510f, 0.965f, alpha); // #3B82F6
    D2D1_COLOR_F purple = D2D1::ColorF(0.576f, 0.200f, 0.918f, alpha);   // #9333EA
    D2D1_COLOR_F red = D2D1::ColorF(0.937f, 0.267f, 0.267f, alpha);

    winrt::com_ptr<ID2D1SolidColorBrush> pill_bg, pill_brd, blue_br, blue_dot_br, card_read, card_unread, brd_unread, side_bg, purple_tint, purple_br, sw_off, white_br, red_br, red_tint;
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.055f * alpha) : D2D1::ColorF(1, 1, 1, 0.06f * alpha), pill_bg.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.11f * alpha) : D2D1::ColorF(1, 1, 1, 0.10f * alpha), pill_brd.put());
    dc->CreateSolidColorBrush(blue_act, blue_br.put());
    dc->CreateSolidColorBrush(blue_dot, blue_dot_br.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.035f * alpha) : D2D1::ColorF(1, 1, 1, 0.032f * alpha), card_read.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.068f * alpha) : D2D1::ColorF(1, 1, 1, 0.072f * alpha), card_unread.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.14f * alpha) : D2D1::ColorF(1, 1, 1, 0.15f * alpha), brd_unread.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.045f * alpha) : D2D1::ColorF(1, 1, 1, 0.05f * alpha), side_bg.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(0.659f, 0.333f, 0.969f, 0.20f * alpha), purple_tint.put());
    dc->CreateSolidColorBrush(purple, purple_br.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.18f * alpha) : D2D1::ColorF(1, 1, 1, 0.20f * alpha), sw_off.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, alpha), white_br.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(0.863f, 0.149f, 0.149f, alpha), red_br.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(0.937f, 0.267f, 0.267f, 0.16f * alpha), red_tint.put());

    // 1. Top Category Filter Pills
    auto draw_pill = [&](const D2D1_RECT_F& pr, const std::wstring& label, bool active) {
        if (active && blue_br) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(pr, 11.0f, 11.0f), blue_br.get());
        } else if (pill_bg && pill_brd) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(pr, 11.0f, 11.0f), pill_bg.get());
            dc->DrawRoundedRectangle(D2D1::RoundedRect(pr, 11.0f, 11.0f), pill_brd.get(), 1.0f);
        }
        D2D1_COLOR_F ptxt = active ? D2D1::ColorF(1, 1, 1, alpha)
            : (is_light ? D2D1::ColorF(0.18f, 0.22f, 0.30f, 0.85f * alpha) : D2D1::ColorF(1, 1, 1, 0.72f * alpha));
        draw_notif_text(dc, dwrite, label, 11.0f, DWRITE_FONT_WEIGHT_MEDIUM, pr, ptxt, DWRITE_TEXT_ALIGNMENT_CENTER);
    };

    int unread = notif_unread_count(st);
    draw_pill(rc.pill_all, std::wstring(trw(L"Semua ", L"All ")) + std::to_wstring(st.items.size()), st.filter_category == NotchNotifCategory::All && st.filter_app.empty());
    draw_pill(rc.pill_unread, unread > 0 ? (std::wstring(trw(L"Belum ", L"Unread ")) + std::to_wstring(unread)) : std::wstring(trw(L"Belum", L"Unread")), st.filter_category == NotchNotifCategory::Unread);
    draw_pill(rc.pill_reminder, trw(L"Pengingat", L"Reminders"), st.filter_category == NotchNotifCategory::Reminder);
    draw_pill(rc.pill_message, trw(L"Pesan", L"Messages"), st.filter_category == NotchNotifCategory::Message);
    draw_pill(rc.pill_system, trw(L"Sistem", L"System"), st.filter_category == NotchNotifCategory::System);

    if (!st.filter_app.empty() && rc.pill_app_chip.right > rc.pill_app_chip.left + 20.0f) {
        winrt::com_ptr<ID2D1SolidColorBrush> chip_bg;
        dc->CreateSolidColorBrush(D2D1::ColorF(0.22f, 0.51f, 0.96f, 0.20f * alpha), chip_bg.put());
        if (chip_bg) dc->FillRoundedRectangle(D2D1::RoundedRect(rc.pill_app_chip, 11.0f, 11.0f), chip_bg.get());
        draw_notif_text(dc, dwrite, to_wide(st.filter_app) + L" \u00D7", 11.0f, DWRITE_FONT_WEIGHT_MEDIUM,
            rc.pill_app_chip, D2D1::ColorF(0.576f, 0.773f, 0.992f, alpha), DWRITE_TEXT_ALIGNMENT_CENTER);
    }

    // Global Actions (Mark All Read + 2-Step Clear All)
    if (unread > 0 && pill_bg && pill_brd) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(rc.btn_mark_read, 12.0f, 12.0f), pill_bg.get());
        dc->DrawRoundedRectangle(D2D1::RoundedRect(rc.btn_mark_read, 12.0f, 12.0f), pill_brd.get(), 1.0f);
        draw_lucide_icon(dc, LucideIcon::CheckCheck, rc.btn_mark_read.left + 13.0f, (rc.btn_mark_read.top + rc.btn_mark_read.bottom) * 0.5f, 11.0f, blue_dot, 2.0f);
        draw_notif_text(dc, dwrite, trw(L"Baca semua", L"Mark read"), 10.0f, DWRITE_FONT_WEIGHT_MEDIUM,
            D2D1::RectF(rc.btn_mark_read.left + 22.0f, rc.btn_mark_read.top, rc.btn_mark_read.right - 6.0f, rc.btn_mark_read.bottom),
            is_light ? D2D1::ColorF(0.14f, 0.18f, 0.26f, 0.88f * alpha) : D2D1::ColorF(1, 1, 1, 0.78f * alpha));
    }
    if (!st.items.empty()) {
        float cx = (rc.btn_clear_all.left + rc.btn_clear_all.right) * 0.5f;
        float cy = (rc.btn_clear_all.top + rc.btn_clear_all.bottom) * 0.5f;
        if (st.armed_clear_all && red_br) {
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 12.0f, 12.0f), red_br.get());
            draw_lucide_icon(dc, LucideIcon::Trash2, cx, cy, 11.0f, D2D1::ColorF(1, 1, 1, alpha), 2.1f);
        } else if (pill_bg && pill_brd) {
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 12.0f, 12.0f), pill_bg.get());
            dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 12.0f, 12.0f), pill_brd.get(), 1.0f);
            draw_lucide_icon(dc, LucideIcon::Trash2, cx, cy, 11.0f, inter.hovered == NotchNotifHitZone::ClearAllBtn ? red : sub, 2.0f);
        }
    }

    // 2. Left Column: Notification Cards List (clipped)
    auto filtered = compute_filtered(st);
    dc->PushAxisAlignedClip(rc.list_area, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    if (filtered.empty()) {
        float cx = (rc.list_area.left + rc.list_area.right) * 0.5f;
        float cy = (rc.list_area.top + rc.list_area.bottom) * 0.5f;
        draw_lucide_icon(dc, LucideIcon::Bell, cx, cy - 18.0f, 20.0f, is_light ? D2D1::ColorF(0, 0, 0, 0.25f * alpha) : D2D1::ColorF(1, 1, 1, 0.25f * alpha), 1.6f);
        draw_notif_text(dc, dwrite, trw(L"Belum ada notifikasi", L"No notifications"), 12.0f, DWRITE_FONT_WEIGHT_MEDIUM,
            D2D1::RectF(rc.list_area.left, cy - 2.0f, rc.list_area.right, cy + 16.0f), fg, DWRITE_TEXT_ALIGNMENT_CENTER);
        draw_notif_text(dc, dwrite, trw(L"Semua notifikasi baru akan muncul di sini", L"All new notifications will appear here"), 10.0f, DWRITE_FONT_WEIGHT_NORMAL,
            D2D1::RectF(rc.list_area.left, cy + 16.0f, rc.list_area.right, cy + 32.0f), sub, DWRITE_TEXT_ALIGNMENT_CENTER);
    } else {
        float y = rc.list_area.top - st.list_scroll_y;
        std::string last_group;
        for (const auto* it : filtered) {
            if (it->date_group != last_group) {
                last_group = it->date_group;
                std::wstring grp_lbl = to_wide(last_group);
                if (last_group == "TODAY") grp_lbl = trw(L"HARI INI", L"TODAY");
                else if (last_group == "YESTERDAY") grp_lbl = trw(L"KEMARIN", L"YESTERDAY");
                else if (last_group == "OLDER") grp_lbl = trw(L"LAMA", L"OLDER");
                draw_notif_text(dc, dwrite, grp_lbl, 10.0f, DWRITE_FONT_WEIGHT_BOLD,
                    D2D1::RectF(rc.list_area.left + 4.0f, y, rc.list_area.right, y + 16.0f), sub);
                y += 18.0f;
            }
            D2D1_RECT_F card = D2D1::RectF(rc.list_area.left, y, rc.list_area.right - 2.0f, y + 52.0f);
            if (!it->read && card_unread && brd_unread) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(card, 14.0f, 14.0f), card_unread.get());
                dc->DrawRoundedRectangle(D2D1::RoundedRect(card, 14.0f, 14.0f), brd_unread.get(), 1.0f);
            } else if (card_read && pill_brd) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(card, 14.0f, 14.0f), card_read.get());
                dc->DrawRoundedRectangle(D2D1::RoundedRect(card, 14.0f, 14.0f), pill_brd.get(), 1.0f);
            }
            // App icon badge (30x30) — real brand logo or native Windows app icon
            D2D1_RECT_F ib = D2D1::RectF(card.left + 10.0f, card.top + 11.0f, card.left + 40.0f, card.top + 41.0f);
            draw_notch_app_logo_box(dc, ib, 10.0f, it->app_name, "", false, alpha, true, it->aumid);

            // Title + Unread Blue Dot + Time + Delete Trash2
            float tl = ib.right + 10.0f;
            float tr = card.right - 68.0f;
            draw_notif_text(dc, dwrite, to_wide(it->title), 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                D2D1::RectF(tl, card.top + 7.0f, tr, card.top + 24.0f), fg);
            if (!it->read && blue_dot_br) {
                float dx = std::min(tr + 6.0f, tl + static_cast<float>(it->title.size()) * 6.5f + 8.0f);
                dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(dx, card.top + 15.5f), 3.0f, 3.0f), blue_dot_br.get());
            }
            draw_notif_text(dc, dwrite, to_wide(it->time_label), 10.0f, DWRITE_FONT_WEIGHT_MEDIUM,
                D2D1::RectF(card.right - 64.0f, card.top + 7.0f, card.right - 32.0f, card.top + 24.0f), sub, DWRITE_TEXT_ALIGNMENT_TRAILING);

            float dcx = card.right - 18.0f;
            float dcy = card.top + 15.5f;
            bool del_hov = (inter.hovered == NotchNotifHitZone::NotifItemDeleteBtn && inter.hovered_item_id == it->id);
            if (del_hov && red_tint) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(dcx, dcy), 9.5f, 9.5f), red_tint.get());
            else if (pill_bg) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(dcx, dcy), 9.5f, 9.5f), pill_bg.get());
            draw_lucide_icon(dc, LucideIcon::Trash2, dcx, dcy, 9.5f, del_hov ? red : sub, 2.0f);

            // Body line
            D2D1_COLOR_F body_c = is_light ? D2D1::ColorF(0.20f, 0.24f, 0.32f, 0.85f * alpha) : D2D1::ColorF(1, 1, 1, 0.65f * alpha);
            draw_notif_text(dc, dwrite, to_wide(it->body), 11.0f, DWRITE_FONT_WEIGHT_NORMAL,
                D2D1::RectF(tl, card.top + 25.0f, card.right - 12.0f, card.bottom - 6.0f), body_c);
            y += 58.0f;
        }
    }
    dc->PopAxisAlignedClip();

    // 3. Right Column: Card 1 (Do Not Disturb) + Card 2 (PER APP)
    if (side_bg && pill_brd) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(rc.dnd_card, 14.0f, 14.0f), side_bg.get());
        dc->DrawRoundedRectangle(D2D1::RoundedRect(rc.dnd_card, 14.0f, 14.0f), pill_brd.get(), 1.0f);
        dc->FillRoundedRectangle(D2D1::RoundedRect(rc.per_app_card, 14.0f, 14.0f), side_bg.get());
        dc->DrawRoundedRectangle(D2D1::RoundedRect(rc.per_app_card, 14.0f, 14.0f), pill_brd.get(), 1.0f);
    }
    float dnd_cy = (rc.dnd_card.top + rc.dnd_card.bottom) * 0.5f;
    if (purple_tint) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(rc.dnd_card.left + 24.0f, dnd_cy), 14.0f, 14.0f), purple_tint.get());
    draw_lucide_icon(dc, LucideIcon::Moon, rc.dnd_card.left + 24.0f, dnd_cy, 14.0f, D2D1::ColorF(0.753f, 0.518f, 0.988f, alpha), 2.1f);
    draw_notif_text(dc, dwrite, trw(L"Jangan Ganggu", L"Do Not Disturb"), 11.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
        D2D1::RectF(rc.dnd_card.left + 44.0f, rc.dnd_card.top + 7.0f, rc.dnd_card.right - 46.0f, rc.dnd_card.top + 23.0f), fg);
    draw_notif_text(dc, dwrite, st.dnd_active ? trw(L"Aktif", L"Active") : L"22:00 \u2013 06:00", 9.5f, DWRITE_FONT_WEIGHT_NORMAL,
        D2D1::RectF(rc.dnd_card.left + 44.0f, rc.dnd_card.top + 23.0f, rc.dnd_card.right - 46.0f, rc.dnd_card.bottom - 7.0f), sub);

    float sw_x = rc.dnd_card.right - 44.0f;
    float sw_y = dnd_cy - 9.5f;
    dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(sw_x, sw_y, sw_x + 34.0f, sw_y + 19.0f), 9.5f, 9.5f),
        st.dnd_active ? purple_br.get() : sw_off.get());
    if (white_br) {
        dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(st.dnd_active ? (sw_x + 24.5f) : (sw_x + 9.5f), sw_y + 9.5f), 7.5f, 7.5f), white_br.get());
    }

    // PER APP Card
    draw_notif_text(dc, dwrite, trw(L"PER APLIKASI", L"PER APP"), 10.0f, DWRITE_FONT_WEIGHT_BOLD,
        D2D1::RectF(rc.per_app_card.left + 12.0f, rc.per_app_card.top + 6.0f, rc.per_app_card.right - 48.0f, rc.per_app_card.top + 20.0f), sub);
    if (!st.filter_app.empty()) {
        draw_notif_text(dc, dwrite, L"Reset", 9.5f, DWRITE_FONT_WEIGHT_MEDIUM, rc.per_app_reset, blue_dot, DWRITE_TEXT_ALIGNMENT_TRAILING);
    }

    auto apps = compute_per_app_list(st);
    D2D1_RECT_F app_clip = D2D1::RectF(rc.per_app_card.left + 6.0f, rc.per_app_card.top + 22.0f, rc.per_app_card.right - 6.0f, rc.per_app_card.bottom - 6.0f);
    dc->PushAxisAlignedClip(app_clip, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    float ay = app_clip.top;
    for (const auto& a : apps) {
        D2D1_RECT_F row = D2D1::RectF(app_clip.left, ay, app_clip.right, ay + 24.0f);
        bool sel = (st.filter_app == a.name);
        if (sel && card_unread) dc->FillRoundedRectangle(D2D1::RoundedRect(row, 8.0f, 8.0f), card_unread.get());
        D2D1_RECT_F ab = D2D1::RectF(row.left + 4.0f, row.top + 3.0f, row.left + 22.0f, row.top + 21.0f);
        draw_notch_app_logo_box(dc, ab, 5.0f, a.name, "", false, alpha, true, a.aumid);
        D2D1_COLOR_F app_c = sel ? fg : (is_light ? D2D1::ColorF(0.14f, 0.18f, 0.26f, 0.90f * alpha) : D2D1::ColorF(1, 1, 1, 0.82f * alpha));
        draw_notif_text(dc, dwrite, to_wide(a.name), 11.0f, sel ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_NORMAL,
            D2D1::RectF(ab.right + 6.0f, row.top, row.right - 40.0f, row.bottom), app_c);
        draw_notif_text(dc, dwrite, std::to_wstring(a.count), 10.5f, DWRITE_FONT_WEIGHT_NORMAL,
            D2D1::RectF(row.right - 42.0f, row.top, row.right - 24.0f, row.bottom), sub, DWRITE_TEXT_ALIGNMENT_TRAILING);

        bool muted = notif_is_app_muted(st, a.name);
        float mcx = row.right - 12.0f;
        float mcy = (row.top + row.bottom) * 0.5f;
        if (muted && red_tint) dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(mcx - 9.0f, mcy - 9.0f, mcx + 9.0f, mcy + 9.0f), 5.0f, 5.0f), red_tint.get());
        draw_lucide_icon(dc, muted ? LucideIcon::BellOff : LucideIcon::Bell, mcx, mcy, 10.5f, muted ? red : sub, 2.0f);
        ay += 25.0f;
    }
    dc->PopAxisAlignedClip();
}

NotchNotifHitResult hit_test_notch_notif_panel(
    const D2D1_RECT_F& content_rect,
    const NotchNotifState& st,
    float x_dip,
    float y_dip
) {
    NotifRects rc = compute_notif_rects(content_rect, st);
    if (pt_in_rect(rc.pill_all, x_dip, y_dip)) return { NotchNotifHitZone::FilterAll, -1, {} };
    if (pt_in_rect(rc.pill_unread, x_dip, y_dip)) return { NotchNotifHitZone::FilterUnread, -1, {} };
    if (pt_in_rect(rc.pill_reminder, x_dip, y_dip)) return { NotchNotifHitZone::FilterReminder, -1, {} };
    if (pt_in_rect(rc.pill_message, x_dip, y_dip)) return { NotchNotifHitZone::FilterMessage, -1, {} };
    if (pt_in_rect(rc.pill_system, x_dip, y_dip)) return { NotchNotifHitZone::FilterSystem, -1, {} };
    if (!st.filter_app.empty() && pt_in_rect(rc.pill_app_chip, x_dip, y_dip)) return { NotchNotifHitZone::ClearAppFilterChip, -1, {} };
    if (notif_unread_count(st) > 0 && pt_in_rect(rc.btn_mark_read, x_dip, y_dip)) return { NotchNotifHitZone::MarkAllReadBtn, -1, {} };
    if (!st.items.empty() && pt_in_rect(rc.btn_clear_all, x_dip, y_dip)) return { NotchNotifHitZone::ClearAllBtn, -1, {} };
    if (pt_in_rect(rc.dnd_card, x_dip, y_dip)) return { NotchNotifHitZone::DndToggleCard, -1, {} };
    if (!st.filter_app.empty() && pt_in_rect(rc.per_app_reset, x_dip, y_dip)) return { NotchNotifHitZone::PerAppResetBtn, -1, {} };

    if (pt_in_rect(rc.list_area, x_dip, y_dip)) {
        auto filtered = compute_filtered(st);
        float y = rc.list_area.top - st.list_scroll_y;
        std::string last_group;
        for (const auto* it : filtered) {
            if (it->date_group != last_group) { last_group = it->date_group; y += 18.0f; }
            D2D1_RECT_F card = D2D1::RectF(rc.list_area.left, y, rc.list_area.right - 2.0f, y + 52.0f);
            if (pt_in_rect(card, x_dip, y_dip)) {
                D2D1_RECT_F del_rc = D2D1::RectF(card.right - 29.0f, card.top + 4.0f, card.right - 6.0f, card.top + 27.0f);
                if (pt_in_rect(del_rc, x_dip, y_dip)) return { NotchNotifHitZone::NotifItemDeleteBtn, it->id, {} };
                return { NotchNotifHitZone::NotifItemBody, it->id, {} };
            }
            y += 58.0f;
        }
    }

    D2D1_RECT_F app_clip = D2D1::RectF(rc.per_app_card.left + 6.0f, rc.per_app_card.top + 22.0f, rc.per_app_card.right - 6.0f, rc.per_app_card.bottom - 6.0f);
    if (pt_in_rect(app_clip, x_dip, y_dip)) {
        auto apps = compute_per_app_list(st);
        float ay = app_clip.top;
        for (const auto& a : apps) {
            D2D1_RECT_F row = D2D1::RectF(app_clip.left, ay, app_clip.right, ay + 24.0f);
            if (pt_in_rect(row, x_dip, y_dip)) {
                if (x_dip >= row.right - 22.0f) return { NotchNotifHitZone::PerAppMuteBtn, -1, a.name };
                return { NotchNotifHitZone::PerAppRow, -1, a.name };
            }
            ay += 25.0f;
        }
    }
    return {};
}

} // namespace gili
