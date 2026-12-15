#include "notch/notch_control_submenus.h"
#include "core/i18n.h"
#include "notch/notch_idle_glyphs.h"
#include "notch/notch_lucide_icons.h"

#include <winrt/base.h>

#include <algorithm>
#include <string>

namespace gili {

namespace {

std::wstring utf8_to_wide_sub(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return {};
    std::wstring out(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), out.data(), n);
    return out;
}

bool pt_in_sub(const D2D1_RECT_F& r, float x, float y) {
    return x >= r.left && x <= r.right && y >= r.top && y <= r.bottom;
}

struct SubmenuRects {
    D2D1_RECT_F btn_back{};
    D2D1_RECT_F toggle_sw{};
    D2D1_RECT_F list_area{};
    D2D1_RECT_F btn_refresh{};
    D2D1_RECT_F btn_settings{};
};

SubmenuRects compute_submenu_rects(const D2D1_RECT_F& rc) {
    SubmenuRects r{};
    float left = rc.left + 12.0f;
    float right = rc.right - 12.0f;
    float top = rc.top + 2.0f;

    r.btn_back = D2D1::RectF(left, top, left + 26.0f, top + 26.0f);
    r.toggle_sw = D2D1::RectF(right - 40.0f, top + 2.0f, right, top + 24.0f);

    float footer_h = 30.0f;
    float footer_top = rc.bottom - footer_h - 4.0f;
    r.list_area = D2D1::RectF(left, top + 34.0f, right, footer_top - 6.0f);

    r.btn_refresh = D2D1::RectF(left, footer_top, left + 100.0f, footer_top + footer_h);
    r.btn_settings = D2D1::RectF(right - 134.0f, footer_top, right, footer_top + footer_h);
    return r;
}

D2D1_RECT_F compute_mode_dropdown_box(const D2D1_RECT_F& mode_tile) {
    float top = mode_tile.bottom + 4.0f;
    float w = 246.0f;
    float h = 4.0f + 4.0f * 36.0f + 6.0f;
    return D2D1::RectF(mode_tile.left, top, mode_tile.left + w, top + h);
}

D2D1_RECT_F compute_power_dropdown_box(const D2D1_RECT_F& session_card, NotchPendingPower pending) {
    float top = session_card.bottom + 5.0f;
    float w = 176.0f;
    float h = (pending != NotchPendingPower::None) ? 124.0f : 84.0f;
    return D2D1::RectF(session_card.right - w, top, session_card.right, top + h);
}

} // namespace

void draw_notch_control_submenu(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& content_rect,
    const NotchControlState& st,
    const NotchControlInteraction& inter,
    bool is_light,
    float alpha
) {
    if (!dc || !dwrite || alpha <= 0.02f) return;
    SubmenuRects r = compute_submenu_rects(content_rect);
    bool is_wifi = (st.active_submenu == NotchControlSubmenu::Wifi);
    bool enabled = is_wifi ? st.wifi_on : st.bt_on;

    D2D1_COLOR_F fg = is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, alpha) : D2D1::ColorF(1, 1, 1, alpha);
    D2D1_COLOR_F muted = is_light ? D2D1::ColorF(0.35f, 0.37f, 0.43f, alpha) : D2D1::ColorF(0.63f, 0.63f, 0.67f, alpha);
    D2D1_COLOR_F blue = D2D1::ColorF(0.22f, 0.51f, 0.96f, alpha);

    // Header: [ < ]  Title  [ Toggle Switch ]
    {
        bool hov = (inter.hovered == NotchControlHitZone::SubmenuBack);
        winrt::com_ptr<ID2D1SolidColorBrush> bg;
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, (hov ? 0.10f : 0.05f) * alpha)
            : D2D1::ColorF(1, 1, 1, (hov ? 0.16f : 0.09f) * alpha), bg.put());
        float cx = (r.btn_back.left + r.btn_back.right) * 0.5f;
        float cy = (r.btn_back.top + r.btn_back.bottom) * 0.5f;
        if (bg) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 13.0f, 13.0f), bg.get());
        draw_lucide_icon(dc, LucideIcon::ChevronLeft, cx, cy, 15.0f, fg, 2.0f);
    }

    draw_notch_text(dc, dwrite, is_wifi ? L"Wi-Fi" : L"Bluetooth", L"Segoe UI", 14.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
        D2D1::RectF(r.btn_back.right + 10.0f, r.btn_back.top, r.toggle_sw.left - 10.0f, r.btn_back.bottom), fg, DWRITE_TEXT_ALIGNMENT_LEADING);

    // Toggle Switch (40x22)
    {
        winrt::com_ptr<ID2D1SolidColorBrush> sw_bg, knob;
        dc->CreateSolidColorBrush(enabled ? blue : (is_light ? D2D1::ColorF(0, 0, 0, 0.15f * alpha) : D2D1::ColorF(1, 1, 1, 0.20f * alpha)), sw_bg.put());
        dc->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, alpha), knob.put());
        if (sw_bg) dc->FillRoundedRectangle(D2D1::RoundedRect(r.toggle_sw, 11.0f, 11.0f), sw_bg.get());
        float kx = enabled ? (r.toggle_sw.right - 11.0f) : (r.toggle_sw.left + 11.0f);
        float ky = (r.toggle_sw.top + r.toggle_sw.bottom) * 0.5f;
        if (knob) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(kx, ky), 9.0f, 9.0f), knob.get());
    }

    // List Body
    if (!enabled) {
        draw_notch_text(dc, dwrite, is_wifi ? trw(L"Wi-Fi dimatikan", L"Wi-Fi is turned off") : trw(L"Bluetooth dimatikan", L"Bluetooth is turned off"),
            L"Segoe UI", 12.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, r.list_area, muted);
    } else {
        float row_h = 44.0f;
        float row_gap = 6.0f;
        float y = r.list_area.top;
        int count = is_wifi ? static_cast<int>(st.wifi_networks.size()) : static_cast<int>(st.bt_devices.size());

        for (int i = 0; i < count && y + row_h <= r.list_area.bottom + 2.0f; ++i) {
            D2D1_RECT_F row = D2D1::RectF(r.list_area.left, y, r.list_area.right, y + row_h);
            bool conn = is_wifi ? st.wifi_networks[static_cast<size_t>(i)].is_connected : st.bt_devices[static_cast<size_t>(i)].is_connected;
            bool hov = (inter.hovered == NotchControlHitZone::SubmenuItemRow && inter.hovered_item_index == i);

            winrt::com_ptr<ID2D1SolidColorBrush> rbg, rbrd, cbg;
            D2D1_COLOR_F bg_col = conn
                ? D2D1::ColorF(0.22f, 0.51f, 0.96f, 0.16f * alpha)
                : (is_light ? D2D1::ColorF(0, 0, 0, (hov ? 0.08f : 0.045f) * alpha)
                            : D2D1::ColorF(0.06f, 0.07f, 0.10f, (hov ? 0.48f : 0.34f) * alpha));
            D2D1_COLOR_F brd_col = conn ? D2D1::ColorF(0.22f, 0.51f, 0.96f, 0.40f * alpha) : (is_light ? D2D1::ColorF(0, 0, 0, 0.12f * alpha) : D2D1::ColorF(1, 1, 1, 0.14f * alpha));
            dc->CreateSolidColorBrush(bg_col, rbg.put());
            dc->CreateSolidColorBrush(brd_col, rbrd.put());
            dc->CreateSolidColorBrush(conn ? blue : (is_light ? D2D1::ColorF(0, 0, 0, 0.08f * alpha) : D2D1::ColorF(1, 1, 1, 0.12f * alpha)), cbg.put());

            D2D1_ROUNDED_RECT rr{ row, 12.0f, 12.0f };
            if (rbg) dc->FillRoundedRectangle(rr, rbg.get());
            if (rbrd) dc->DrawRoundedRectangle(rr, rbrd.get(), 1.0f);

            float cy = (row.top + row.bottom) * 0.5f;
            float cx = row.left + 22.0f;
            if (cbg) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 14.0f, 14.0f), cbg.get());
            draw_lucide_icon(dc, is_wifi ? LucideIcon::Wifi : LucideIcon::Bluetooth, cx, cy, 14.5f,
                conn ? D2D1::ColorF(1, 1, 1, alpha) : muted, 2.0f);

            std::string name = is_wifi ? st.wifi_networks[static_cast<size_t>(i)].ssid : st.bt_devices[static_cast<size_t>(i)].name;
            std::string sub;
            if (is_wifi) {
                const auto& net = st.wifi_networks[static_cast<size_t>(i)];
                sub = conn ? (std::string(tr("Terhubung · ", "Connected · ")) + std::to_string(st.network_ping_ms) + " ms")
                           : (std::string(tr("Sinyal ", "Signal ")) + std::to_string(net.signal_pct) + "%" + (net.is_secure ? tr(" · Aman", " · Secured") : tr(" · Terbuka", " · Open")));
            } else {
                const auto& dev = st.bt_devices[static_cast<size_t>(i)];
                sub = conn ? (dev.battery_pct >= 0 ? (std::string(tr("Terhubung · Baterai ", "Connected · Battery ")) + std::to_string(dev.battery_pct) + "%") : tr("Terhubung", "Connected"))
                           : tr("Dipasangkan", "Paired");
            }

            draw_notch_text(dc, dwrite, utf8_to_wide_sub(name), L"Segoe UI", 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                D2D1::RectF(row.left + 44.0f, row.top + 6.0f, row.right - 96.0f, cy + 1.0f), fg, DWRITE_TEXT_ALIGNMENT_LEADING);
            draw_notch_text(dc, dwrite, utf8_to_wide_sub(sub), L"Segoe UI", 10.0f, DWRITE_FONT_WEIGHT_NORMAL,
                D2D1::RectF(row.left + 44.0f, cy + 1.0f, row.right - 96.0f, row.bottom - 5.0f),
                conn ? D2D1::ColorF(0.49f, 0.72f, 1.0f, alpha) : muted, DWRITE_TEXT_ALIGNMENT_LEADING);

            // Right action pill ("Disconnect" or "Connect")
            D2D1_RECT_F act_rc = D2D1::RectF(row.right - 84.0f, cy - 11.0f, row.right - 10.0f, cy + 11.0f);
            winrt::com_ptr<ID2D1SolidColorBrush> abg;
            dc->CreateSolidColorBrush(conn ? D2D1::ColorF(1, 1, 1, 0.10f * alpha) : D2D1::ColorF(0.22f, 0.51f, 0.96f, 0.22f * alpha), abg.put());
            if (abg) dc->FillRoundedRectangle(D2D1::RoundedRect(act_rc, 11.0f, 11.0f), abg.get());
            draw_notch_text(dc, dwrite, conn ? trw(L"Putuskan", L"Disconnect") : trw(L"Hubungkan", L"Connect"), L"Segoe UI", 10.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                act_rc, conn ? fg : D2D1::ColorF(0.55f, 0.78f, 1.0f, alpha));

            y += row_h + row_gap;
        }
    }

    // Footer: [↻ Refresh] ... [ExternalLink Open Settings]
    auto draw_footer_pill = [&](const D2D1_RECT_F& brc, LucideIcon ic, const std::wstring& txt, bool hov) {
        winrt::com_ptr<ID2D1SolidColorBrush> bg;
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, (hov ? 0.10f : 0.055f) * alpha) : D2D1::ColorF(0.06f, 0.07f, 0.10f, (hov ? 0.48f : 0.34f) * alpha), bg.put());
        if (bg) dc->FillRoundedRectangle(D2D1::RoundedRect(brc, 10.0f, 10.0f), bg.get());
        float cy = (brc.top + brc.bottom) * 0.5f;
        draw_lucide_icon(dc, ic, brc.left + 16.0f, cy, 12.5f, fg, 2.0f);
        draw_notch_text(dc, dwrite, txt, L"Segoe UI", 11.0f, DWRITE_FONT_WEIGHT_MEDIUM,
            D2D1::RectF(brc.left + 28.0f, brc.top, brc.right - 8.0f, brc.bottom), fg, DWRITE_TEXT_ALIGNMENT_LEADING);
    };
    draw_footer_pill(r.btn_refresh, LucideIcon::RotateCw, trw(L"Segarkan", L"Refresh"), inter.hovered == NotchControlHitZone::SubmenuRefreshBtn);
    draw_footer_pill(r.btn_settings, LucideIcon::ExternalLink, trw(L"Setelan Windows", L"Windows Settings"), inter.hovered == NotchControlHitZone::SubmenuSettingsBtn);
}

NotchControlHitResult hit_test_notch_control_submenu(
    const D2D1_RECT_F& content_rect,
    const NotchControlState& st,
    float x_dip,
    float y_dip
) {
    SubmenuRects r = compute_submenu_rects(content_rect);
    NotchControlHitResult res{};
    if (pt_in_sub(r.btn_back, x_dip, y_dip)) { res.zone = NotchControlHitZone::SubmenuBack; return res; }
    if (pt_in_sub(r.toggle_sw, x_dip, y_dip)) { res.zone = NotchControlHitZone::SubmenuToggleSwitch; return res; }
    if (pt_in_sub(r.btn_refresh, x_dip, y_dip)) { res.zone = NotchControlHitZone::SubmenuRefreshBtn; return res; }
    if (pt_in_sub(r.btn_settings, x_dip, y_dip)) { res.zone = NotchControlHitZone::SubmenuSettingsBtn; return res; }

    bool is_wifi = (st.active_submenu == NotchControlSubmenu::Wifi);
    bool enabled = is_wifi ? st.wifi_on : st.bt_on;
    if (enabled && pt_in_sub(r.list_area, x_dip, y_dip)) {
        int count = is_wifi ? static_cast<int>(st.wifi_networks.size()) : static_cast<int>(st.bt_devices.size());
        float y = r.list_area.top;
        for (int i = 0; i < count; ++i) {
            D2D1_RECT_F row = D2D1::RectF(r.list_area.left, y, r.list_area.right, y + 44.0f);
            if (pt_in_sub(row, x_dip, y_dip)) {
                res.zone = NotchControlHitZone::SubmenuItemRow;
                res.item_index = i;
                return res;
            }
            y += 50.0f;
        }
    }
    return res;
}

void draw_notch_mode_dropdown(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& mode_tile_rect,
    const NotchControlState& st,
    const NotchControlInteraction& inter,
    bool is_light,
    float alpha
) {
    if (!dc || !dwrite) return;
    D2D1_RECT_F box = compute_mode_dropdown_box(mode_tile_rect);

    winrt::com_ptr<ID2D1SolidColorBrush> bg, brd;
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.96f, 0.96f, 0.98f, 0.88f * alpha) : D2D1::ColorF(0.06f, 0.07f, 0.10f, 0.84f * alpha), bg.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.14f * alpha) : D2D1::ColorF(1, 1, 1, 0.18f * alpha), brd.put());
    D2D1_ROUNDED_RECT rr{ box, 14.0f, 14.0f };
    if (bg) dc->FillRoundedRectangle(rr, bg.get());
    if (brd) dc->DrawRoundedRectangle(rr, brd.get(), 1.0f);

    const NotchFocusMode modes[4] = { NotchFocusMode::Normal, NotchFocusMode::Dnd, NotchFocusMode::Gaming, NotchFocusMode::Sleep };
    const LucideIcon icons[4] = { LucideIcon::Bell, LucideIcon::BellOff, LucideIcon::Gamepad2, LucideIcon::BedDouble };
    const D2D1_COLOR_F ic_cols[4] = {
        D2D1::ColorF(0.984f, 0.749f, 0.141f, alpha),
        D2D1::ColorF(0.506f, 0.549f, 0.973f, alpha),
        D2D1::ColorF(0.984f, 0.443f, 0.522f, alpha),
        D2D1::ColorF(0.176f, 0.831f, 0.749f, alpha)
    };

    float y = box.top + 5.0f;
    for (int i = 0; i < 4; ++i) {
        D2D1_RECT_F row = D2D1::RectF(box.left + 5.0f, y, box.right - 5.0f, y + 34.0f);
        bool sel = (st.focus_mode == modes[i]);
        bool hov = (inter.hovered == NotchControlHitZone::ModeDropdownItem && inter.hovered_item_index == i);
        if (sel || hov) {
            winrt::com_ptr<ID2D1SolidColorBrush> rb;
            D2D1_COLOR_F rc = sel ? D2D1::ColorF(1, 1, 1, 0.16f * alpha) : D2D1::ColorF(1, 1, 1, 0.07f * alpha);
            if (SUCCEEDED(dc->CreateSolidColorBrush(rc, rb.put()))) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(row, 9.0f, 9.0f), rb.get());
            }
        }
        float cy = (row.top + row.bottom) * 0.5f;
        winrt::com_ptr<ID2D1SolidColorBrush> cb;
        if (SUCCEEDED(dc->CreateSolidColorBrush(sel ? D2D1::ColorF(1, 1, 1, 0.20f * alpha) : D2D1::ColorF(1, 1, 1, 0.10f * alpha), cb.put()))) {
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(row.left + 18.0f, cy), 11.0f, 11.0f), cb.get());
        }
        draw_lucide_icon(dc, icons[i], row.left + 18.0f, cy, 13.0f, ic_cols[i], 2.0f);

        D2D1_COLOR_F fg = is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, alpha) : D2D1::ColorF(1, 1, 1, alpha);
        D2D1_COLOR_F sub = D2D1::ColorF(0.63f, 0.63f, 0.67f, alpha);
        draw_notch_text(dc, dwrite, utf8_to_wide_sub(notch_focus_mode_label(modes[i])), L"Segoe UI", 11.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(row.left + 36.0f, row.top + 3.0f, row.right - 24.0f, cy + 1.0f), fg, DWRITE_TEXT_ALIGNMENT_LEADING);
        draw_notch_text(dc, dwrite, utf8_to_wide_sub(notch_focus_mode_desc(modes[i])), L"Segoe UI", 9.5f, DWRITE_FONT_WEIGHT_NORMAL,
            D2D1::RectF(row.left + 36.0f, cy + 1.0f, row.right - 24.0f, row.bottom - 3.0f), sub, DWRITE_TEXT_ALIGNMENT_LEADING);

        if (sel) {
            draw_lucide_icon(dc, LucideIcon::Check, row.right - 14.0f, cy, 13.0f, D2D1::ColorF(0.498f, 0.690f, 1.0f, alpha), 2.5f);
        }
        y += 36.0f;
    }
}

NotchControlHitResult hit_test_notch_mode_dropdown(
    const D2D1_RECT_F& mode_tile_rect,
    float x_dip,
    float y_dip
) {
    D2D1_RECT_F box = compute_mode_dropdown_box(mode_tile_rect);
    NotchControlHitResult res{};
    if (!pt_in_sub(box, x_dip, y_dip)) {
        res.zone = NotchControlHitZone::OverlayBackdrop;
        return res;
    }
    float y = box.top + 5.0f;
    for (int i = 0; i < 4; ++i) {
        D2D1_RECT_F row = D2D1::RectF(box.left + 5.0f, y, box.right - 5.0f, y + 34.0f);
        if (pt_in_sub(row, x_dip, y_dip)) {
            res.zone = NotchControlHitZone::ModeDropdownItem;
            res.item_index = i;
            return res;
        }
        y += 36.0f;
    }
    return res;
}

void draw_notch_power_dropdown(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& session_card_rect,
    const NotchControlState& st,
    const NotchControlInteraction& inter,
    bool is_light,
    float alpha
) {
    if (!dc || !dwrite) return;
    D2D1_RECT_F box = compute_power_dropdown_box(session_card_rect, st.pending_power);

    winrt::com_ptr<ID2D1SolidColorBrush> bg, brd;
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.96f, 0.96f, 0.98f, 0.88f * alpha) : D2D1::ColorF(0.06f, 0.07f, 0.10f, 0.84f * alpha), bg.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.14f * alpha) : D2D1::ColorF(1, 1, 1, 0.18f * alpha), brd.put());
    D2D1_ROUNDED_RECT rr{ box, 15.0f, 15.0f };
    if (bg) dc->FillRoundedRectangle(rr, bg.get());
    if (brd) dc->DrawRoundedRectangle(rr, brd.get(), 1.0f);

    D2D1_COLOR_F fg = is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, alpha) : D2D1::ColorF(0.894f, 0.894f, 0.906f, alpha);
    D2D1_COLOR_F coral = D2D1::ColorF(1.0f, 0.608f, 0.561f, alpha);

    if (st.pending_power != NotchPendingPower::None) {
        // 2-step confirmation inline box
        D2D1_RECT_F card = D2D1::RectF(box.left + 8.0f, box.top + 8.0f, box.right - 8.0f, box.bottom - 8.0f);
        winrt::com_ptr<ID2D1SolidColorBrush> cbg, cbrd, rbtn;
        dc->CreateSolidColorBrush(D2D1::ColorF(1.0f, 0.42f, 0.353f, 0.10f * alpha), cbg.put());
        dc->CreateSolidColorBrush(D2D1::ColorF(1.0f, 0.42f, 0.353f, 0.25f * alpha), cbrd.put());
        dc->CreateSolidColorBrush(D2D1::ColorF(0.863f, 0.149f, 0.149f, alpha), rbtn.put());
        if (cbg) dc->FillRoundedRectangle(D2D1::RoundedRect(card, 10.0f, 10.0f), cbg.get());
        if (cbrd) dc->DrawRoundedRectangle(D2D1::RoundedRect(card, 10.0f, 10.0f), cbrd.get(), 1.0f);

        bool is_res = (st.pending_power == NotchPendingPower::Restart);
        draw_notch_text(dc, dwrite, is_res ? trw(L"Mulai ulang PC ini?", L"Restart this PC now?") : trw(L"Matikan PC sekarang?", L"Shut down PC now?"),
            L"Segoe UI", 11.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(card.left + 8.0f, card.top + 10.0f, card.right - 8.0f, card.top + 46.0f), coral);

        float bw = (card.right - card.left - 22.0f) * 0.5f;
        D2D1_RECT_F cancel_rc = D2D1::RectF(card.left + 8.0f, card.bottom - 34.0f, card.left + 8.0f + bw, card.bottom - 8.0f);
        D2D1_RECT_F exec_rc = D2D1::RectF(cancel_rc.right + 6.0f, card.bottom - 34.0f, card.right - 8.0f, card.bottom - 8.0f);

        if (inter.hovered == NotchControlHitZone::PowerConfirmCancel) {
            winrt::com_ptr<ID2D1SolidColorBrush> hb;
            if (SUCCEEDED(dc->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 0.08f * alpha), hb.put()))) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(cancel_rc, 8.0f, 8.0f), hb.get());
            }
        }
        draw_notch_text(dc, dwrite, trw(L"Batal", L"Cancel"), L"Segoe UI", 11.0f, DWRITE_FONT_WEIGHT_MEDIUM, cancel_rc, D2D1::ColorF(0.63f, 0.63f, 0.67f, alpha));
        if (rbtn) dc->FillRoundedRectangle(D2D1::RoundedRect(exec_rc, 8.0f, 8.0f), rbtn.get());
        draw_notch_text(dc, dwrite, is_res ? trw(L"Mulai Ulang", L"Restart") : trw(L"Matikan", L"Shut Down"), L"Segoe UI", 11.0f, DWRITE_FONT_WEIGHT_BOLD, exec_rc, D2D1::ColorF(1, 1, 1, alpha));
        return;
    }

    D2D1_RECT_F r1 = D2D1::RectF(box.left + 6.0f, box.top + 6.0f, box.right - 6.0f, box.top + 40.0f);
    D2D1_RECT_F r2 = D2D1::RectF(box.left + 6.0f, box.top + 44.0f, box.right - 6.0f, box.top + 78.0f);

    if (inter.hovered == NotchControlHitZone::PowerRestartItem) {
        winrt::com_ptr<ID2D1SolidColorBrush> hb;
        if (SUCCEEDED(dc->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 0.06f * alpha), hb.put()))) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(r1, 10.0f, 10.0f), hb.get());
        }
    }
    draw_lucide_icon(dc, LucideIcon::RotateCcw, r1.left + 16.0f, (r1.top + r1.bottom) * 0.5f, 14.0f, D2D1::ColorF(0.22f, 0.74f, 0.97f, alpha), 2.0f);
    draw_notch_text(dc, dwrite, trw(L"Mulai Ulang", L"Restart"), L"Segoe UI", 12.0f, DWRITE_FONT_WEIGHT_MEDIUM,
        D2D1::RectF(r1.left + 34.0f, r1.top, r1.right - 8.0f, r1.bottom), fg, DWRITE_TEXT_ALIGNMENT_LEADING);

    if (inter.hovered == NotchControlHitZone::PowerShutdownItem) {
        winrt::com_ptr<ID2D1SolidColorBrush> hb;
        if (SUCCEEDED(dc->CreateSolidColorBrush(D2D1::ColorF(1.0f, 0.42f, 0.353f, 0.16f * alpha), hb.put()))) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(r2, 10.0f, 10.0f), hb.get());
        }
    }
    draw_lucide_icon(dc, LucideIcon::Power, r2.left + 16.0f, (r2.top + r2.bottom) * 0.5f, 14.0f, coral, 2.0f);
    draw_notch_text(dc, dwrite, trw(L"Matikan", L"Shut Down"), L"Segoe UI", 12.0f, DWRITE_FONT_WEIGHT_MEDIUM,
        D2D1::RectF(r2.left + 34.0f, r2.top, r2.right - 8.0f, r2.bottom), coral, DWRITE_TEXT_ALIGNMENT_LEADING);
}

NotchControlHitResult hit_test_notch_power_dropdown(
    const D2D1_RECT_F& session_card_rect,
    const NotchControlState& st,
    float x_dip,
    float y_dip
) {
    D2D1_RECT_F box = compute_power_dropdown_box(session_card_rect, st.pending_power);
    NotchControlHitResult res{};
    if (!pt_in_sub(box, x_dip, y_dip)) {
        res.zone = NotchControlHitZone::OverlayBackdrop;
        return res;
    }
    if (st.pending_power != NotchPendingPower::None) {
        D2D1_RECT_F card = D2D1::RectF(box.left + 8.0f, box.top + 8.0f, box.right - 8.0f, box.bottom - 8.0f);
        float bw = (card.right - card.left - 22.0f) * 0.5f;
        D2D1_RECT_F cancel_rc = D2D1::RectF(card.left + 8.0f, card.bottom - 34.0f, card.left + 8.0f + bw, card.bottom - 8.0f);
        D2D1_RECT_F exec_rc = D2D1::RectF(cancel_rc.right + 6.0f, card.bottom - 34.0f, card.right - 8.0f, card.bottom - 8.0f);
        if (pt_in_sub(cancel_rc, x_dip, y_dip)) { res.zone = NotchControlHitZone::PowerConfirmCancel; return res; }
        if (pt_in_sub(exec_rc, x_dip, y_dip)) { res.zone = NotchControlHitZone::PowerConfirmExecute; return res; }
        return res;
    }
    D2D1_RECT_F r1 = D2D1::RectF(box.left + 6.0f, box.top + 6.0f, box.right - 6.0f, box.top + 40.0f);
    D2D1_RECT_F r2 = D2D1::RectF(box.left + 6.0f, box.top + 44.0f, box.right - 6.0f, box.top + 78.0f);
    if (pt_in_sub(r1, x_dip, y_dip)) { res.zone = NotchControlHitZone::PowerRestartItem; return res; }
    if (pt_in_sub(r2, x_dip, y_dip)) { res.zone = NotchControlHitZone::PowerShutdownItem; return res; }
    return res;
}

} // namespace gili
