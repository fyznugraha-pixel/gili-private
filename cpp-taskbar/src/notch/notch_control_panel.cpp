#include "notch/notch_control_panel.h"
#include "core/i18n.h"
#include "notch/notch_control_submenus.h"
#include "notch/notch_idle_glyphs.h"
#include "notch/notch_lucide_icons.h"

#include <winrt/base.h>

#include <algorithm>
#include <cmath>

namespace gili {

namespace {

std::wstring utf8_to_wide_cc(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return {};
    std::wstring out(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), out.data(), n);
    return out;
}

bool pt_in_cc(const D2D1_RECT_F& r, float x, float y) {
    return x >= r.left && x <= r.right && y >= r.top && y <= r.bottom;
}

struct ControlRects {
    D2D1_RECT_F wifi{};
    D2D1_RECT_F mode{};
    D2D1_RECT_F bt{};
    D2D1_RECT_F hotspot{};
    D2D1_RECT_F session_card{};
    D2D1_RECT_F btn_lock{};
    D2D1_RECT_F btn_sleep{};
    D2D1_RECT_F btn_power{};
    D2D1_RECT_F quick_card{};
    D2D1_RECT_F btn_snip{};
    D2D1_RECT_F btn_clip{};
    D2D1_RECT_F btn_todo{};
    D2D1_RECT_F btn_files{};
    D2D1_RECT_F bright_slider{};
    D2D1_RECT_F bright_pct{};
    D2D1_RECT_F bright_mode_btn{};
    D2D1_RECT_F vol_slider{};
    D2D1_RECT_F vol_pct{};
    D2D1_RECT_F vol_mixer_btn{};
};

ControlRects compute_control_rects(const D2D1_RECT_F& rc) {
    ControlRects r{};
    float px = 12.0f; // PanelFrame content already has 12px inset -> 24px total px-6
    float left = rc.left + px;
    float right = rc.right - px;
    float top = rc.top + 2.0f;

    float right_col_w = 208.0f;
    float col_gap = 10.0f;
    float left_grid_w = std::max(240.0f, (right - left) - right_col_w - col_gap);
    float tile_gap = 6.0f;
    float tile_w = (left_grid_w - tile_gap) * 0.5f;
    float tile_h = 50.0f;

    r.wifi = D2D1::RectF(left, top, left + tile_w, top + tile_h);
    r.mode = D2D1::RectF(r.wifi.right + tile_gap, top, left + left_grid_w, top + tile_h);
    r.bt = D2D1::RectF(left, top + tile_h + tile_gap, left + tile_w, top + tile_h * 2.0f + tile_gap);
    r.hotspot = D2D1::RectF(r.bt.right + tile_gap, r.bt.top, left + left_grid_w, r.bt.bottom);

    float rx = left + left_grid_w + col_gap;
    r.session_card = D2D1::RectF(rx, top, right, top + tile_h);
    float pad = 6.0f;
    float iy = top + pad + 1.0f;
    float ih = 36.0f;
    r.btn_lock = D2D1::RectF(rx + pad, iy, rx + pad + 36.0f, iy + ih);
    r.btn_sleep = D2D1::RectF(r.btn_lock.right + 6.0f, iy, r.btn_lock.right + 42.0f, iy + ih);
    r.btn_power = D2D1::RectF(r.btn_sleep.right + 6.0f, iy, right - pad, iy + ih);

    r.quick_card = D2D1::RectF(rx, r.bt.top, right, r.bt.bottom);
    float qy = r.quick_card.top + pad + 1.0f;
    float qw = (right - rx - pad * 2.0f - 18.0f) * 0.25f;
    r.btn_snip = D2D1::RectF(rx + pad, qy, rx + pad + qw, qy + ih);
    r.btn_clip = D2D1::RectF(r.btn_snip.right + 6.0f, qy, r.btn_snip.right + 6.0f + qw, qy + ih);
    r.btn_todo = D2D1::RectF(r.btn_clip.right + 6.0f, qy, r.btn_clip.right + 6.0f + qw, qy + ih);
    r.btn_files = D2D1::RectF(r.btn_todo.right + 6.0f, qy, right - pad, qy + ih);

    // Bottom Sliders: 2 rows of 30px full-pill sliders
    float s1_top = r.bt.bottom + 8.0f;
    float sh = 30.0f;
    float pct_w = 38.0f;
    float btn_w = 30.0f;
    float s_right = right - btn_w - 10.0f - pct_w - 10.0f;

    r.bright_slider = D2D1::RectF(left, s1_top, s_right, s1_top + sh);
    r.bright_pct = D2D1::RectF(s_right + 10.0f, s1_top, s_right + 10.0f + pct_w, s1_top + sh);
    r.bright_mode_btn = D2D1::RectF(right - btn_w, s1_top, right, s1_top + sh);

    float s2_top = s1_top + sh + 6.0f;
    r.vol_slider = D2D1::RectF(left, s2_top, s_right, s2_top + sh);
    r.vol_pct = D2D1::RectF(s_right + 10.0f, s2_top, s_right + 10.0f + pct_w, s2_top + sh);
    r.vol_mixer_btn = D2D1::RectF(right - btn_w, s2_top, right, s2_top + sh);

    return r;
}

void draw_tile_card(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& rc,
    bool active,
    bool hovered,
    D2D1_COLOR_F active_bg,
    D2D1_COLOR_F active_border,
    D2D1_COLOR_F circle_bg,
    D2D1_COLOR_F icon_col,
    LucideIcon icon,
    const std::wstring& title,
    const std::wstring& subtitle,
    D2D1_COLOR_F sub_col,
    bool show_chevron,
    bool chevron_down,
    bool is_light,
    float alpha
) {
    D2D1_COLOR_F bg = active
        ? active_bg
        : (is_light ? D2D1::ColorF(0, 0, 0, (hovered ? 0.08f : 0.05f) * alpha)
                    : D2D1::ColorF(0.063f, 0.063f, 0.082f, alpha));
    D2D1_COLOR_F brd = active
        ? active_border
        : (is_light ? D2D1::ColorF(0, 0, 0, 0.12f * alpha)
                    : (hovered ? D2D1::ColorF(0.165f, 0.165f, 0.20f, alpha) : D2D1::ColorF(0.118f, 0.118f, 0.145f, alpha)));

    winrt::com_ptr<ID2D1SolidColorBrush> bg_br, brd_br, circ_br;
    dc->CreateSolidColorBrush(bg, bg_br.put());
    dc->CreateSolidColorBrush(brd, brd_br.put());
    dc->CreateSolidColorBrush(circle_bg, circ_br.put());

    D2D1_ROUNDED_RECT rr{ rc, 15.0f, 15.0f };
    if (bg_br) dc->FillRoundedRectangle(rr, bg_br.get());
    if (brd_br) dc->DrawRoundedRectangle(rr, brd_br.get(), 1.0f);

    float cy = (rc.top + rc.bottom) * 0.5f;
    float cx = rc.left + 10.0f + 16.0f;
    if (circ_br) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 16.0f, 16.0f), circ_br.get());
    draw_lucide_icon(dc, icon, cx, cy, 16.0f, icon_col, 2.0f);

    float text_l = rc.left + 50.0f;
    float text_r = show_chevron ? (rc.right - 26.0f) : (rc.right - 10.0f);
    D2D1_COLOR_F fg = is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, alpha) : D2D1::ColorF(1, 1, 1, alpha);
    draw_notch_text(dc, dwrite, title, L"Segoe UI", 12.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
        D2D1::RectF(text_l, rc.top + 8.0f, text_r, cy + 1.0f), fg, DWRITE_TEXT_ALIGNMENT_LEADING);
    draw_notch_text(dc, dwrite, subtitle, L"Segoe UI", 10.5f, DWRITE_FONT_WEIGHT_NORMAL,
        D2D1::RectF(text_l, cy + 1.0f, text_r, rc.bottom - 7.0f), sub_col, DWRITE_TEXT_ALIGNMENT_LEADING);

    if (show_chevron) {
        D2D1_COLOR_F chev_col = is_light ? D2D1::ColorF(0.35f, 0.37f, 0.43f, alpha) : D2D1::ColorF(0.68f, 0.68f, 0.72f, alpha);
        LucideIcon chev_ic = chevron_down ? LucideIcon::ChevronDown : LucideIcon::ChevronRight;
        draw_lucide_icon(dc, chev_ic, rc.right - 15.0f, cy, 14.5f, chev_col, 2.0f);
    }
}

void draw_pill_slider(
    ID2D1DeviceContext* dc,
    const D2D1_RECT_F& rc,
    int pct,
    LucideIcon icon,
    bool is_light,
    float alpha
) {
    float h = rc.bottom - rc.top;
    float rad = h * 0.5f;
    float ratio = std::clamp(static_cast<float>(pct) / 100.0f, 0.0f, 1.0f);

    winrt::com_ptr<ID2D1SolidColorBrush> trk_br, fill_br;
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.10f * alpha) : D2D1::ColorF(0.082f, 0.082f, 0.106f, alpha), trk_br.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.10f, 0.12f, 0.18f, alpha) : D2D1::ColorF(0.894f, 0.894f, 0.906f, alpha), fill_br.put());

    D2D1_ROUNDED_RECT rr{ rc, rad, rad };
    if (trk_br) dc->FillRoundedRectangle(rr, trk_br.get());

    // Clip fill strictly inside the rounded pill silhouette
    winrt::com_ptr<ID2D1Factory> factory;
    dc->GetFactory(factory.put());
    winrt::com_ptr<ID2D1RoundedRectangleGeometry> pill_geo;
    if (factory && fill_br && ratio > 0.01f && SUCCEEDED(factory->CreateRoundedRectangleGeometry(rr, pill_geo.put()))) {
        winrt::com_ptr<ID2D1Layer> layer;
        if (SUCCEEDED(dc->CreateLayer(nullptr, layer.put()))) {
            dc->PushLayer(D2D1::LayerParameters(rc, pill_geo.get()), layer.get());
            float fw = (rc.right - rc.left) * ratio;
            dc->FillRectangle(D2D1::RectF(rc.left, rc.top, rc.left + fw, rc.bottom), fill_br.get());
            dc->PopLayer();
        }
    }

    D2D1_COLOR_F ic_col = (pct > 10)
        ? (is_light ? D2D1::ColorF(1, 1, 1, alpha) : D2D1::ColorF(0.043f, 0.043f, 0.051f, alpha))
        : (is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, alpha) : D2D1::ColorF(0.894f, 0.894f, 0.906f, alpha));
    draw_lucide_icon(dc, icon, rc.left + 18.0f, (rc.top + rc.bottom) * 0.5f, 14.5f, ic_col, 2.0f);
}

} // namespace

const char* notch_focus_mode_label(NotchFocusMode mode) {
    switch (mode) {
        case NotchFocusMode::Dnd:    return tr("Jangan Ganggu", "Do Not Disturb");
        case NotchFocusMode::Gaming: return tr("Gaming", "Gaming");
        case NotchFocusMode::Sleep:  return tr("Tidur", "Sleep");
        case NotchFocusMode::Normal:
        default:                     return tr("Normal", "Normal");
    }
}

const char* notch_focus_mode_desc(NotchFocusMode mode) {
    switch (mode) {
        case NotchFocusMode::Dnd:    return tr("Bisukan banner & suara", "Silence banners & sounds");
        case NotchFocusMode::Gaming: return tr("Ringan, sembunyikan popup", "Low overhead, hide popups");
        case NotchFocusMode::Sleep:  return tr("Redupkan layar & bisukan", "Dim screen & mute alerts");
        case NotchFocusMode::Normal:
        default:                     return tr("Semua notifikasi aktif", "All notifications enabled");
    }
}

void populate_demo_control_center_state(NotchControlState& out) {
    out.wifi_networks = {
        { "Gili_5G", 94, true, true },
        { "Studio_Fiber_6G", 82, false, true },
        { "CoffeeShop_Free", 64, false, false },
        { "Office_Mesh", 51, false, true }
    };
    out.bt_devices = {
        { "AirPods Pro", true, 92 },
        { "Keychron K2 Pro", true, 78 },
        { "MX Master 3S", false, -1 },
        { "Sony WH-1000XM5", false, -1 }
    };
}

NotchFocusMode next_notch_focus_mode(NotchFocusMode mode) {
    switch (mode) {
        case NotchFocusMode::Normal: return NotchFocusMode::Dnd;
        case NotchFocusMode::Dnd:    return NotchFocusMode::Gaming;
        case NotchFocusMode::Gaming: return NotchFocusMode::Sleep;
        case NotchFocusMode::Sleep:  return NotchFocusMode::Normal;
    }
    return NotchFocusMode::Normal;
}

NotchBrightnessMode next_notch_brightness_mode(NotchBrightnessMode mode) {
    switch (mode) {
        case NotchBrightnessMode::Auto:    return NotchBrightnessMode::Manual;
        case NotchBrightnessMode::Manual:  return NotchBrightnessMode::Reading;
        case NotchBrightnessMode::Reading: return NotchBrightnessMode::Auto;
    }
    return NotchBrightnessMode::Auto;
}

void draw_notch_control_center_panel(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& content_rect,
    const NotchControlState& st,
    const NotchControlInteraction& inter,
    bool is_light,
    float alpha
) {
    if (!dc || !dwrite || alpha <= 0.02f) return;

    if (st.active_submenu != NotchControlSubmenu::None) {
        draw_notch_control_submenu(dc, dwrite, content_rect, st, inter, is_light, alpha);
        return;
    }

    ControlRects r = compute_control_rects(content_rect);
    bool overlay_open = (st.mode_dropdown_open || st.power_menu_open);
    float dim_other = overlay_open ? (alpha * 0.30f) : alpha;
    float mode_a = st.mode_dropdown_open ? alpha : dim_other;
    float sess_a = st.power_menu_open ? alpha : dim_other;

    D2D1_COLOR_F blue_bg = D2D1::ColorF(0.22f, 0.51f, 0.96f, 0.16f * dim_other);
    D2D1_COLOR_F blue_brd = D2D1::ColorF(0.22f, 0.51f, 0.96f, 0.40f * dim_other);
    D2D1_COLOR_F blue_circ = D2D1::ColorF(0.22f, 0.51f, 0.96f, dim_other);
    D2D1_COLOR_F off_circ = is_light ? D2D1::ColorF(0, 0, 0, 0.08f * dim_other) : D2D1::ColorF(0.114f, 0.114f, 0.145f, dim_other);
    D2D1_COLOR_F sub_muted = is_light ? D2D1::ColorF(0.35f, 0.37f, 0.43f, dim_other) : D2D1::ColorF(0.68f, 0.68f, 0.72f, dim_other);
    D2D1_COLOR_F white_a = D2D1::ColorF(1, 1, 1, dim_other);

    // 1) Wi-Fi Tile
    bool wifi_act = st.wifi_on && st.wifi_connected;
    bool wifi_hov = (inter.hovered == NotchControlHitZone::WifiToggleIcon || inter.hovered == NotchControlHitZone::WifiOpenSubmenu);
    std::string wifi_sub = !st.wifi_on ? tr("Nonaktif", "Off") : (st.wifi_connected ? (st.wifi_name + " · " + std::to_string(st.network_ping_ms) + " ms") : tr("Tidak Terhubung", "Not Connected"));
    draw_tile_card(dc, dwrite, r.wifi, wifi_act, wifi_hov,
        blue_bg, blue_brd, wifi_act ? blue_circ : off_circ,
        wifi_act ? white_a : (st.wifi_on ? blue_circ : sub_muted),
        st.wifi_on ? LucideIcon::Wifi : LucideIcon::WifiOff, L"Wi-Fi", utf8_to_wide_cc(wifi_sub), sub_muted, true, false, is_light, dim_other);

    // 2) Focus Mode Tile
    bool mode_act = (st.focus_mode != NotchFocusMode::Normal);
    bool mode_hov = (inter.hovered == NotchControlHitZone::ModeQuickDndIcon || inter.hovered == NotchControlHitZone::ModeOpenDropdown);
    D2D1_COLOR_F m_bg = D2D1::ColorF(0.22f, 0.51f, 0.96f, 0.16f * mode_a);
    D2D1_COLOR_F m_brd = D2D1::ColorF(0.22f, 0.51f, 0.96f, 0.40f * mode_a);
    D2D1_COLOR_F m_circ = is_light ? D2D1::ColorF(0, 0, 0, 0.08f * mode_a) : D2D1::ColorF(0.114f, 0.114f, 0.145f, mode_a);
    D2D1_COLOR_F m_ic = D2D1::ColorF(0.984f, 0.749f, 0.141f, mode_a);
    D2D1_COLOR_F m_sub = is_light ? D2D1::ColorF(0.35f, 0.37f, 0.43f, mode_a) : D2D1::ColorF(0.68f, 0.68f, 0.72f, mode_a);
    LucideIcon m_icon = LucideIcon::Bell;
    if (st.focus_mode == NotchFocusMode::Dnd) {
        m_bg = D2D1::ColorF(0.388f, 0.400f, 0.945f, 0.16f * mode_a);
        m_brd = D2D1::ColorF(0.388f, 0.400f, 0.945f, 0.40f * mode_a);
        m_circ = D2D1::ColorF(0.388f, 0.400f, 0.945f, mode_a);
        m_ic = D2D1::ColorF(1, 1, 1, mode_a);
        m_sub = D2D1::ColorF(0.647f, 0.706f, 0.988f, mode_a);
        m_icon = LucideIcon::BellOff;
    } else if (st.focus_mode == NotchFocusMode::Gaming) {
        m_bg = D2D1::ColorF(0.957f, 0.247f, 0.369f, 0.16f * mode_a);
        m_brd = D2D1::ColorF(0.957f, 0.247f, 0.369f, 0.40f * mode_a);
        m_circ = D2D1::ColorF(0.957f, 0.247f, 0.369f, mode_a);
        m_ic = D2D1::ColorF(1, 1, 1, mode_a);
        m_sub = D2D1::ColorF(0.992f, 0.643f, 0.686f, mode_a);
        m_icon = LucideIcon::Gamepad2;
    } else if (st.focus_mode == NotchFocusMode::Sleep) {
        m_bg = D2D1::ColorF(0.078f, 0.722f, 0.651f, 0.16f * mode_a);
        m_brd = D2D1::ColorF(0.078f, 0.722f, 0.651f, 0.40f * mode_a);
        m_circ = D2D1::ColorF(0.078f, 0.722f, 0.651f, mode_a);
        m_ic = D2D1::ColorF(1, 1, 1, mode_a);
        m_sub = D2D1::ColorF(0.369f, 0.918f, 0.831f, mode_a);
        m_icon = LucideIcon::BedDouble;
    }
    draw_tile_card(dc, dwrite, r.mode, mode_act, mode_hov,
        m_bg, m_brd, m_circ, m_ic, m_icon, L"Mode", utf8_to_wide_cc(notch_focus_mode_label(st.focus_mode)), m_sub, !st.mode_dropdown_open, true, is_light, mode_a);
    if (st.mode_dropdown_open) {
        float mcy = (r.mode.top + r.mode.bottom) * 0.5f;
        D2D1_COLOR_F chev_col = is_light ? D2D1::ColorF(0.35f, 0.37f, 0.43f, mode_a) : D2D1::ColorF(0.68f, 0.68f, 0.72f, mode_a);
        draw_lucide_icon(dc, LucideIcon::ChevronUp, r.mode.right - 15.0f, mcy, 14.5f, chev_col, 2.0f);
    }

    // 3) Bluetooth Tile
    bool bt_act = st.bt_on && st.bt_connected;
    bool bt_hov = (inter.hovered == NotchControlHitZone::BluetoothToggleIcon || inter.hovered == NotchControlHitZone::BluetoothOpenSubmenu);
    std::string bt_sub = !st.bt_on ? tr("Nonaktif", "Off") : (st.bt_connected ? (st.bt_name + " · " + std::to_string(st.bt_battery_pct) + "%") : tr("Tidak Terhubung", "Not Connected"));
    draw_tile_card(dc, dwrite, r.bt, bt_act, bt_hov,
        blue_bg, blue_brd, bt_act ? blue_circ : off_circ, bt_act ? white_a : sub_muted,
        LucideIcon::Bluetooth, L"Bluetooth", utf8_to_wide_cc(bt_sub), sub_muted, true, false, is_light, dim_other);

    // 4) Hotspot Tile
    draw_tile_card(dc, dwrite, r.hotspot, st.hotspot_on, inter.hovered == NotchControlHitZone::HotspotTile,
        blue_bg, blue_brd, st.hotspot_on ? blue_circ : off_circ, st.hotspot_on ? white_a : D2D1::ColorF(0.77f, 0.77f, 0.80f, dim_other),
        LucideIcon::Radio, L"Hotspot", st.hotspot_on ? trw(L"Aktif", L"Active") : trw(L"Nonaktif", L"Inactive"), sub_muted, false, false, is_light, dim_other);

    // 5) Right Column Card Containers
    auto draw_card_box = [&](const D2D1_RECT_F& box, float ca) {
        winrt::com_ptr<ID2D1SolidColorBrush> bg, brd;
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.05f * ca) : D2D1::ColorF(0.063f, 0.063f, 0.082f, ca), bg.put());
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.12f * ca) : D2D1::ColorF(0.118f, 0.118f, 0.145f, ca), brd.put());
        D2D1_ROUNDED_RECT rr{ box, 15.0f, 15.0f };
        if (bg) dc->FillRoundedRectangle(rr, bg.get());
        if (brd) dc->DrawRoundedRectangle(rr, brd.get(), 1.0f);
    };
    draw_card_box(r.session_card, sess_a);
    draw_card_box(r.quick_card, dim_other);

    auto draw_sq_btn = [&](const D2D1_RECT_F& brc, LucideIcon ic, bool hov, float ba) {
        winrt::com_ptr<ID2D1SolidColorBrush> bg;
        D2D1_COLOR_F c = is_light
            ? D2D1::ColorF(0, 0, 0, (hov ? 0.12f : 0.07f) * ba)
            : (hov ? D2D1::ColorF(0.153f, 0.153f, 0.196f, ba) : D2D1::ColorF(0.114f, 0.114f, 0.145f, ba));
        if (SUCCEEDED(dc->CreateSolidColorBrush(c, bg.put()))) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(brc, 10.0f, 10.0f), bg.get());
        }
        draw_lucide_icon(dc, ic, (brc.left + brc.right) * 0.5f, (brc.top + brc.bottom) * 0.5f, 15.0f,
            is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, ba) : D2D1::ColorF(0.894f, 0.894f, 0.906f, ba), 2.0f);
    };

    draw_sq_btn(r.btn_lock, LucideIcon::Lock, inter.hovered == NotchControlHitZone::LockBtn, sess_a);
    draw_sq_btn(r.btn_sleep, LucideIcon::Moon, inter.hovered == NotchControlHitZone::SleepBtn, sess_a);

    // Power dropdown button
    {
        bool hov = (inter.hovered == NotchControlHitZone::PowerBtn);
        winrt::com_ptr<ID2D1SolidColorBrush> pbg;
        if (SUCCEEDED(dc->CreateSolidColorBrush(D2D1::ColorF(1.0f, 0.42f, 0.353f, (hov ? 0.22f : 0.14f) * sess_a), pbg.put()))) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(r.btn_power, 10.0f, 10.0f), pbg.get());
        }
        D2D1_COLOR_F coral = D2D1::ColorF(1.0f, 0.608f, 0.561f, sess_a);
        float pcy = (r.btn_power.top + r.btn_power.bottom) * 0.5f;
        draw_lucide_icon(dc, LucideIcon::Power, r.btn_power.left + 17.0f, pcy, 13.5f, coral, 2.2f);
        draw_notch_text(dc, dwrite, trw(L"Daya", L"Power"), L"Segoe UI", 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(r.btn_power.left + 26.0f, r.btn_power.top, r.btn_power.right - 18.0f, r.btn_power.bottom), coral);
        draw_lucide_icon(dc, LucideIcon::ChevronDown, r.btn_power.right - 14.0f, pcy, 12.0f, coral, 2.4f);
    }

    // 4 Quick Action Buttons
    draw_sq_btn(r.btn_snip, LucideIcon::Scissors, inter.hovered == NotchControlHitZone::SnipBtn, dim_other);
    draw_sq_btn(r.btn_clip, LucideIcon::ClipboardList, inter.hovered == NotchControlHitZone::ClipboardBtn, dim_other);
    draw_sq_btn(r.btn_todo, LucideIcon::ListTodo, inter.hovered == NotchControlHitZone::TodoBtn, dim_other);
    draw_sq_btn(r.btn_files, LucideIcon::Folder, inter.hovered == NotchControlHitZone::FilesBtn, dim_other);
    if (st.stashed_files_count > 0) {
        winrt::com_ptr<ID2D1SolidColorBrush> badge_br;
        if (SUCCEEDED(dc->CreateSolidColorBrush(blue_circ, badge_br.put()))) {
            D2D1_RECT_F brc = D2D1::RectF(r.btn_files.right - 10.0f, r.btn_files.top - 4.0f, r.btn_files.right + 4.0f, r.btn_files.top + 10.0f);
            dc->FillRoundedRectangle(D2D1::RoundedRect(brc, 7.0f, 7.0f), badge_br.get());
            draw_notch_text(dc, dwrite, std::to_wstring(st.stashed_files_count), L"Segoe UI", 9.0f, DWRITE_FONT_WEIGHT_BOLD, brc, white_a);
        }
    }

    // 6) Bottom Brightness & Volume Full-Pill Sliders
    D2D1_COLOR_F fg = is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, dim_other) : white_a;
    draw_pill_slider(dc, r.bright_slider, st.brightness_pct, LucideIcon::Sun, is_light, dim_other);
    draw_notch_text(dc, dwrite, std::to_wstring(st.brightness_pct) + L"%", L"Segoe UI", 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
        r.bright_pct, fg, DWRITE_TEXT_ALIGNMENT_TRAILING);

    {
        bool is_auto = (st.brightness_mode == NotchBrightnessMode::Auto);
        bool hov = (inter.hovered == NotchControlHitZone::BrightnessModeBtn);
        winrt::com_ptr<ID2D1SolidColorBrush> bg, brd;
        D2D1_COLOR_F bg_col = is_auto
            ? D2D1::ColorF(0.22f, 0.51f, 0.96f, 0.20f * dim_other)
            : (is_light ? D2D1::ColorF(0, 0, 0, (hov ? 0.12f : 0.07f) * dim_other)
                        : D2D1::ColorF(hov ? 0.133f : 0.090f, hov ? 0.133f : 0.090f, hov ? 0.161f : 0.110f, dim_other));
        dc->CreateSolidColorBrush(bg_col, bg.put());
        float cx = (r.bright_mode_btn.left + r.bright_mode_btn.right) * 0.5f;
        float cy = (r.bright_mode_btn.top + r.bright_mode_btn.bottom) * 0.5f;
        if (bg) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 15.0f, 15.0f), bg.get());
        if (is_auto && SUCCEEDED(dc->CreateSolidColorBrush(blue_brd, brd.put()))) {
            dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 15.0f, 15.0f), brd.get(), 1.0f);
        }
        if (st.brightness_mode == NotchBrightnessMode::Reading) {
            draw_lucide_icon(dc, LucideIcon::Moon, cx, cy, 14.5f, D2D1::ColorF(0.506f, 0.549f, 0.973f, dim_other), 2.0f);
        } else {
            draw_notch_text(dc, dwrite, L"A", L"Segoe UI", 12.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, r.bright_mode_btn,
                is_auto ? blue_circ : fg);
        }
    }

    draw_pill_slider(dc, r.vol_slider, st.volume_pct, LucideIcon::Volume2, is_light, dim_other);
    draw_notch_text(dc, dwrite, std::to_wstring(st.volume_pct) + L"%", L"Segoe UI", 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
        r.vol_pct, fg, DWRITE_TEXT_ALIGNMENT_TRAILING);

    {
        bool hov = (inter.hovered == NotchControlHitZone::VolumeMixerBtn);
        winrt::com_ptr<ID2D1SolidColorBrush> bg;
        D2D1_COLOR_F bg_col = is_light
            ? D2D1::ColorF(0, 0, 0, (hov ? 0.12f : 0.07f) * dim_other)
            : D2D1::ColorF(hov ? 0.133f : 0.090f, hov ? 0.133f : 0.090f, hov ? 0.161f : 0.110f, dim_other);
        float cx = (r.vol_mixer_btn.left + r.vol_mixer_btn.right) * 0.5f;
        float cy = (r.vol_mixer_btn.top + r.vol_mixer_btn.bottom) * 0.5f;
        if (SUCCEEDED(dc->CreateSolidColorBrush(bg_col, bg.put()))) {
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 15.0f, 15.0f), bg.get());
        }
        draw_lucide_icon(dc, LucideIcon::SlidersHorizontal, cx, cy, 14.5f,
            is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, dim_other) : D2D1::ColorF(0.894f, 0.894f, 0.906f, dim_other), 2.0f);
    }

    // 7) Floating Overlays (Focus Mode Dropdown or 2-Step Power Dropdown)
    if (st.mode_dropdown_open) {
        draw_notch_mode_dropdown(dc, dwrite, r.mode, st, inter, is_light, alpha);
    } else if (st.power_menu_open) {
        draw_notch_power_dropdown(dc, dwrite, r.session_card, st, inter, is_light, alpha);
    }
}

NotchControlHitResult hit_test_notch_control_center_panel(
    const D2D1_RECT_F& content_rect,
    const NotchControlState& st,
    float x_dip,
    float y_dip
) {
    if (st.active_submenu != NotchControlSubmenu::None) {
        return hit_test_notch_control_submenu(content_rect, st, x_dip, y_dip);
    }
    ControlRects r = compute_control_rects(content_rect);
    if (st.mode_dropdown_open) {
        return hit_test_notch_mode_dropdown(r.mode, x_dip, y_dip);
    }
    if (st.power_menu_open) {
        return hit_test_notch_power_dropdown(r.session_card, st, x_dip, y_dip);
    }

    NotchControlHitResult res{};
    if (pt_in_cc(r.wifi, x_dip, y_dip)) {
        res.zone = (x_dip <= r.wifi.left + 44.0f) ? NotchControlHitZone::WifiToggleIcon : NotchControlHitZone::WifiOpenSubmenu;
        return res;
    }
    if (pt_in_cc(r.mode, x_dip, y_dip)) {
        res.zone = (x_dip <= r.mode.left + 44.0f) ? NotchControlHitZone::ModeQuickDndIcon : NotchControlHitZone::ModeOpenDropdown;
        return res;
    }
    if (pt_in_cc(r.bt, x_dip, y_dip)) {
        res.zone = (x_dip <= r.bt.left + 44.0f) ? NotchControlHitZone::BluetoothToggleIcon : NotchControlHitZone::BluetoothOpenSubmenu;
        return res;
    }
    if (pt_in_cc(r.hotspot, x_dip, y_dip)) { res.zone = NotchControlHitZone::HotspotTile; return res; }
    if (pt_in_cc(r.btn_lock, x_dip, y_dip)) { res.zone = NotchControlHitZone::LockBtn; return res; }
    if (pt_in_cc(r.btn_sleep, x_dip, y_dip)) { res.zone = NotchControlHitZone::SleepBtn; return res; }
    if (pt_in_cc(r.btn_power, x_dip, y_dip)) { res.zone = NotchControlHitZone::PowerBtn; return res; }
    if (pt_in_cc(r.btn_snip, x_dip, y_dip)) { res.zone = NotchControlHitZone::SnipBtn; return res; }
    if (pt_in_cc(r.btn_clip, x_dip, y_dip)) { res.zone = NotchControlHitZone::ClipboardBtn; return res; }
    if (pt_in_cc(r.btn_todo, x_dip, y_dip)) { res.zone = NotchControlHitZone::TodoBtn; return res; }
    if (pt_in_cc(r.btn_files, x_dip, y_dip)) { res.zone = NotchControlHitZone::FilesBtn; return res; }
    if (pt_in_cc(r.bright_mode_btn, x_dip, y_dip)) { res.zone = NotchControlHitZone::BrightnessModeBtn; return res; }
    if (pt_in_cc(r.vol_mixer_btn, x_dip, y_dip)) { res.zone = NotchControlHitZone::VolumeMixerBtn; return res; }
    if (pt_in_cc(r.bright_slider, x_dip, y_dip)) {
        res.zone = NotchControlHitZone::BrightnessSlider;
        res.bar_ratio = std::clamp((x_dip - r.bright_slider.left) / std::max(1.0f, r.bright_slider.right - r.bright_slider.left), 0.0f, 1.0f);
        return res;
    }
    if (pt_in_cc(r.vol_slider, x_dip, y_dip)) {
        res.zone = NotchControlHitZone::VolumeSlider;
        res.bar_ratio = std::clamp((x_dip - r.vol_slider.left) / std::max(1.0f, r.vol_slider.right - r.vol_slider.left), 0.0f, 1.0f);
        return res;
    }
    return res;
}

} // namespace gili
