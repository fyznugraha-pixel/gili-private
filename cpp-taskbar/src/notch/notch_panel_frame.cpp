#include "notch/notch_panel_frame.h"
#include "core/i18n.h"
#include "notch/notch_idle_glyphs.h"
#include "notch/notch_lucide_icons.h"
#include "notch/notch_tab_order.h"

#include <winrt/base.h>

#include <algorithm>
#include <cmath>

namespace gili {

namespace {

std::wstring utf8_to_wide_pf(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return {};
    std::wstring out(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), out.data(), n);
    return out;
}

bool pt_in_r(const D2D1_RECT_F& r, float x, float y) {
    return x >= r.left && x <= r.right && y >= r.top && y <= r.bottom;
}

struct HeaderRects {
    D2D1_RECT_F status_rc{};
    D2D1_RECT_F title_row{};
    D2D1_RECT_F btn_prev{};
    D2D1_RECT_F btn_notif{};
    D2D1_RECT_F btn_settings{};
    D2D1_RECT_F btn_next{};
    D2D1_RECT_F bottom_pill{};
};

int dock_tab_count(const PanelFrameState& frame) {
    int base = frame.tab_order.empty() ? std::max(0, frame.total_tabs) : static_cast<int>(frame.tab_order.size());
    return base + ((frame.show_settings_button || frame.settings_active) ? 1 : 0);
}

int dock_tab_id_at(const PanelFrameState& frame, int pos) {
    int base = frame.tab_order.empty() ? std::max(0, frame.total_tabs) : static_cast<int>(frame.tab_order.size());
    if (pos == base && (frame.show_settings_button || frame.settings_active)) {
        return kNotchSettingsTabId;
    }
    return pos >= 0 && pos < static_cast<int>(frame.tab_order.size()) ? frame.tab_order[pos] : pos;
}

bool is_dock_tab_active(const PanelFrameState& frame, int tab_id) {
    if (frame.settings_active) return tab_id == kNotchSettingsTabId;
    if (frame.notif_active) return tab_id == kNotchNotifTabId;
    return tab_id == frame.current_tab_idx;
}

HeaderRects compute_header_rects(const D2D1_RECT_F& body_rect, const PanelFrameState& frame) {
    HeaderRects r{};
    float px = 24.0f;
    r.status_rc = D2D1::RectF(body_rect.left + px, body_rect.top + 10.0f, body_rect.right - px, body_rect.top + 32.0f);
    float ty = r.status_rc.bottom + 8.0f;
    r.title_row = D2D1::RectF(body_rect.left + px, ty, body_rect.right - px, ty + 32.0f);

    r.btn_prev = D2D1::RectF(r.title_row.left, ty, r.title_row.left + 32.0f, ty + 32.0f);
    r.btn_notif = D2D1::RectF(r.btn_prev.right + 8.0f, ty, r.btn_prev.right + 40.0f, ty + 32.0f);

    r.btn_next = D2D1::RectF(r.title_row.right - 32.0f, ty, r.title_row.right, ty + 32.0f);
    r.btn_settings = D2D1::RectF(r.btn_next.left - 40.0f, ty, r.btn_next.left - 8.0f, ty + 32.0f);

    // Bottom morphing dots/navbar pill — slim 20px bezel at rest, expands downward with notch when hovered
    int count = dock_tab_count(frame);
    float m = std::clamp(frame.bottom_nav_morph, 0.0f, 1.0f);
    float dots_w = 16.0f + std::max(0, count - 1) * 11.0f + 24.0f;
    float nav_w = static_cast<float>(count) * 32.0f + 16.0f;
    float pill_w = dots_w + (nav_w - dots_w) * m;
    float pill_h = 14.0f + (34.0f - 14.0f) * m;
    float cx = (body_rect.left + body_rect.right) * 0.5f;
    float bottom_y = body_rect.bottom - (3.0f + 3.0f * m);
    r.bottom_pill = D2D1::RectF(cx - pill_w * 0.5f, bottom_y - pill_h, cx + pill_w * 0.5f, bottom_y);
    return r;
}

void draw_nav_circle_bg(ID2D1DeviceContext* dc, const D2D1_RECT_F& rc, bool enabled, bool active, bool hov, bool is_light, float alpha) {
    float cx = (rc.left + rc.right) * 0.5f;
    float cy = (rc.top + rc.bottom) * 0.5f;
    float rad = (rc.right - rc.left) * 0.5f;
    D2D1_COLOR_F bg = active
        ? D2D1::ColorF(0.15f, 0.39f, 0.92f, alpha)
        : (!enabled
            ? (is_light ? D2D1::ColorF(0, 0, 0, 0.03f * alpha) : D2D1::ColorF(1, 1, 1, 0.04f * alpha))
            : (hov ? (is_light ? D2D1::ColorF(0, 0, 0, 0.14f * alpha) : D2D1::ColorF(1, 1, 1, 0.22f * alpha))
                   : (is_light ? D2D1::ColorF(0, 0, 0, 0.08f * alpha) : D2D1::ColorF(1, 1, 1, 0.12f * alpha))));
    D2D1_COLOR_F border = !enabled
        ? (is_light ? D2D1::ColorF(0, 0, 0, 0.05f * alpha) : D2D1::ColorF(1, 1, 1, 0.08f * alpha))
        : (is_light ? D2D1::ColorF(0, 0, 0, 0.12f * alpha) : D2D1::ColorF(1, 1, 1, 0.18f * alpha));

    winrt::com_ptr<ID2D1SolidColorBrush> bg_br, brd_br;
    if (SUCCEEDED(dc->CreateSolidColorBrush(bg, bg_br.put()))) {
        dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), rad, rad), bg_br.get());
    }
    if (!active && SUCCEEDED(dc->CreateSolidColorBrush(border, brd_br.put()))) {
        dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), rad, rad), brd_br.get(), 1.0f);
    }
}

void draw_tab_glyph(ID2D1DeviceContext* dc, int idx, const D2D1_RECT_F& rc, D2D1_COLOR_F col) {
    static const LucideIcon kIcons[] = {
        LucideIcon::Music2,
        LucideIcon::Sliders,
        LucideIcon::ListTodo,
        LucideIcon::Timer,
        LucideIcon::FolderDown,
        LucideIcon::Activity,
        LucideIcon::Volume2,
        LucideIcon::FileText,
        LucideIcon::ClipboardList,
        LucideIcon::Droplet,
        LucideIcon::Moon,
        LucideIcon::MessageCircle,
        LucideIcon::Settings,
        LucideIcon::Bell
    };
    constexpr int kCount = static_cast<int>(sizeof(kIcons) / sizeof(kIcons[0]));
    int safe = (idx >= 0 && idx < kCount) ? idx : 0;
    float cx = (rc.left + rc.right) * 0.5f;
    float cy = (rc.top + rc.bottom) * 0.5f;
    draw_lucide_icon(dc, kIcons[safe], cx, cy, 13.5f, col, 2.2f);
}

} // namespace

D2D1_RECT_F compute_notch_panel_content_rect(const D2D1_RECT_F& body_rect, bool hide_title_bar, bool hide_page_dots, float nav_extra_h) {
    float bottom_inset = hide_page_dots ? 10.0f : (kNotchBottomBezelCollapsed + std::max(0.0f, nav_extra_h));
    return D2D1::RectF(
        body_rect.left + 12.0f,
        body_rect.top + (hide_title_bar ? 38.0f : 76.0f),
        body_rect.right - 12.0f,
        body_rect.bottom - bottom_inset
    );
}

void draw_notch_panel_nav_header(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& body_rect,
    const NotchIdleState& idle,
    const PanelFrameState& frame,
    bool is_light,
    float alpha
) {
    if (!dc || !dwrite || alpha <= 0.02f) return;
    HeaderRects r = compute_header_rects(body_rect, frame);

    // Row 1: Status Bar (iOS Battery Capsule | Full Date & Time | Weather)
    float st_cy = (r.status_rc.top + r.status_rc.bottom) * 0.5f;
    bool bat_green = (idle.battery_charging || idle.battery_percent >= 80);
    bool bat_low = (!idle.battery_charging && idle.battery_percent <= 20);
    D2D1_COLOR_F bat_col = bat_green
        ? (is_light ? D2D1::ColorF(0.11f, 0.58f, 0.27f, alpha) : D2D1::ColorF(0.188f, 0.820f, 0.345f, alpha))
        : (bat_low ? D2D1::ColorF(1.0f, 0.27f, 0.23f, alpha)
                   : (is_light ? D2D1::ColorF(0.11f, 0.11f, 0.12f, alpha) : D2D1::ColorF(0.96f, 0.96f, 0.97f, alpha)));
    D2D1_COLOR_F bat_shell = is_light
        ? D2D1::ColorF(0.11f, 0.11f, 0.12f, 0.38f * alpha)
        : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.44f * alpha);
    D2D1_COLOR_F bat_track = is_light
        ? D2D1::ColorF(0.11f, 0.11f, 0.12f, 0.08f * alpha)
        : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.12f * alpha);

    winrt::com_ptr<ID2D1SolidColorBrush> bat_br, shell_br, track_br;
    dc->CreateSolidColorBrush(bat_col, bat_br.put());
    dc->CreateSolidColorBrush(bat_shell, shell_br.put());
    dc->CreateSolidColorBrush(bat_track, track_br.put());
    if (bat_br && shell_br) {
        float bx = r.status_rc.left;
        float by = st_cy - 5.2f;
        float bw = 19.5f;
        float bh = 10.4f;
        if (track_br) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(bx, by, bx + bw, by + bh), 3.0f, 3.0f), track_br.get());
        }
        dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(bx + 0.55f, by + 0.55f, bx + bw - 0.55f, by + bh - 0.55f), 2.7f, 2.7f), shell_br.get(), 1.1f);
        if (idle.battery_percent > 0) {
            float inner_w = bw - 3.6f;
            float fill_w = std::clamp(static_cast<float>(idle.battery_percent) / 100.0f, 0.12f, 1.0f) * inner_w;
            dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(bx + 1.8f, by + 1.8f, bx + 1.8f + fill_w, by + bh - 1.8f), 1.5f, 1.5f), bat_br.get());
        }
        dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(bx + bw + 1.2f, st_cy - 2.0f, bx + bw + 2.8f, st_cy + 2.0f), 0.8f, 0.8f), shell_br.get());
        if (idle.battery_charging) {
            winrt::com_ptr<ID2D1Factory> fac;
            dc->GetFactory(fac.put());
            winrt::com_ptr<ID2D1PathGeometry> bolt;
            winrt::com_ptr<ID2D1GeometrySink> bs;
            winrt::com_ptr<ID2D1SolidColorBrush> bolt_br;
            D2D1_COLOR_F bc = is_light ? D2D1::ColorF(1, 1, 1, alpha) : D2D1::ColorF(0.03f, 0.04f, 0.06f, 0.92f * alpha);
            if (fac && SUCCEEDED(fac->CreatePathGeometry(bolt.put())) && SUCCEEDED(bolt->Open(bs.put()))
                && SUCCEEDED(dc->CreateSolidColorBrush(bc, bolt_br.put())) && bolt_br) {
                float zcx = bx + bw * 0.5f;
                bs->BeginFigure(D2D1::Point2F(zcx + 0.65f, st_cy - 3.6f), D2D1_FIGURE_BEGIN_FILLED);
                bs->AddLine(D2D1::Point2F(zcx - 2.35f, st_cy + 0.35f));
                bs->AddLine(D2D1::Point2F(zcx - 0.15f, st_cy + 0.35f));
                bs->AddLine(D2D1::Point2F(zcx - 0.65f, st_cy + 3.6f));
                bs->AddLine(D2D1::Point2F(zcx + 2.35f, st_cy - 0.35f));
                bs->AddLine(D2D1::Point2F(zcx + 0.15f, st_cy - 0.35f));
                bs->EndFigure(D2D1_FIGURE_END_CLOSED);
                bs->Close();
                dc->FillGeometry(bolt.get(), bolt_br.get());
            }
        }
    }
    std::wstring bat_txt = std::to_wstring(idle.battery_percent) + L"%";
    draw_notch_text(dc, dwrite, bat_txt, L"Segoe UI", 11.0f, DWRITE_FONT_WEIGHT_MEDIUM,
        D2D1::RectF(r.status_rc.left + 26.5f, r.status_rc.top, r.status_rc.left + 74.0f, r.status_rc.bottom),
        bat_col, DWRITE_TEXT_ALIGNMENT_LEADING);

    D2D1_COLOR_F muted_st = is_light
        ? D2D1::ColorF(0.28f, 0.30f, 0.36f, 0.85f * alpha)
        : D2D1::ColorF(0.63f, 0.63f, 0.67f, alpha);
    static const char* kMonthsId[12] = { "Jan", "Feb", "Mar", "Apr", "Mei", "Jun", "Jul", "Agu", "Sep", "Okt", "Nov", "Des" };
    static const char* kMonthsEn[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    SYSTEMTIME st_now{};
    GetLocalTime(&st_now);
    const char* mon_str = (is_id_ui() ? kMonthsId : kMonthsEn)[std::clamp(static_cast<int>(st_now.wMonth) - 1, 0, 11)];
    std::wstring date_time = utf8_to_wide_pf(idle.date_label + ", " + idle.date_num + " " + mon_str + "   " + idle.time_text);
    draw_notch_text(dc, dwrite, date_time, L"Segoe UI", 11.0f, DWRITE_FONT_WEIGHT_NORMAL, r.status_rc, muted_st);

    // Right: Lucide Sun weather icon + temperature
    std::wstring weather_w = utf8_to_wide_pf(frame.weather_temp);
    float temp_w = measure_dwrite_text_width(dwrite, weather_w, L"Segoe UI", 11.0f, DWRITE_FONT_WEIGHT_NORMAL);
    draw_lucide_icon(dc, LucideIcon::Sun, r.status_rc.right - temp_w - 11.0f, st_cy, 12.0f,
        D2D1::ColorF(0.98f, 0.78f, 0.22f, alpha), 2.0f);
    draw_notch_text(dc, dwrite, weather_w, L"Segoe UI", 11.0f, DWRITE_FONT_WEIGHT_NORMAL,
        D2D1::RectF(r.status_rc.right - temp_w - 2.0f, r.status_rc.top, r.status_rc.right, r.status_rc.bottom),
        muted_st, DWRITE_TEXT_ALIGNMENT_TRAILING);

    // Row 2: Title Bar ([ < ] [ Bell ]  Centered 18px Title  [ Gear ] [ > ])
    if (frame.hide_title_bar) return;
    D2D1_COLOR_F fg = is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, alpha) : D2D1::ColorF(1, 1, 1, 0.94f * alpha);
    D2D1_COLOR_F dis = is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.25f * alpha) : D2D1::ColorF(1, 1, 1, 0.22f * alpha);

    draw_nav_circle_bg(dc, r.btn_prev, frame.has_prev, false, frame.hovered_zone == PanelFrameHitZone::PrevTab, is_light, alpha);
    draw_lucide_icon(dc, LucideIcon::ChevronLeft, (r.btn_prev.left + r.btn_prev.right) * 0.5f, (r.btn_prev.top + r.btn_prev.bottom) * 0.5f, 16.0f, frame.has_prev ? fg : dis, 2.0f);

    draw_nav_circle_bg(dc, r.btn_notif, true, frame.notif_active, frame.hovered_zone == PanelFrameHitZone::Notifications, is_light, alpha);
    draw_lucide_icon(dc, LucideIcon::Bell, (r.btn_notif.left + r.btn_notif.right) * 0.5f, (r.btn_notif.top + r.btn_notif.bottom) * 0.5f, 15.0f, frame.notif_active ? D2D1::ColorF(1, 1, 1, alpha) : fg, 2.0f);
    if (frame.unread_notifs > 0 && !frame.notif_active) {
        winrt::com_ptr<ID2D1SolidColorBrush> dot_br;
        if (SUCCEEDED(dc->CreateSolidColorBrush(D2D1::ColorF(0.23f, 0.51f, 0.96f, alpha), dot_br.put()))) {
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(r.btn_notif.right - 7.0f, r.btn_notif.top + 7.0f), 3.0f, 3.0f), dot_br.get());
        }
    }

    // Centered 18px Semibold Title
    std::wstring title_w = utf8_to_wide_pf(frame.title);
    draw_notch_text(dc, dwrite, title_w, L"Segoe UI", 18.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
        D2D1::RectF(r.btn_notif.right + 12.0f, r.title_row.top, r.btn_settings.left - 12.0f, r.title_row.bottom), fg);

    if (frame.show_settings_button || frame.settings_active) {
        draw_nav_circle_bg(dc, r.btn_settings, true, frame.settings_active, frame.hovered_zone == PanelFrameHitZone::Settings, is_light, alpha);
        draw_lucide_icon(dc, frame.settings_active ? LucideIcon::House : LucideIcon::Settings,
            (r.btn_settings.left + r.btn_settings.right) * 0.5f, (r.btn_settings.top + r.btn_settings.bottom) * 0.5f,
            15.0f, frame.settings_active ? D2D1::ColorF(1, 1, 1, alpha) : fg, 2.0f);
    }

    draw_nav_circle_bg(dc, r.btn_next, frame.has_next, false, frame.hovered_zone == PanelFrameHitZone::NextTab, is_light, alpha);
    draw_lucide_icon(dc, LucideIcon::ChevronRight, (r.btn_next.left + r.btn_next.right) * 0.5f, (r.btn_next.top + r.btn_next.bottom) * 0.5f, 16.0f, frame.has_next ? fg : dis, 2.0f);
}

void draw_notch_panel_page_dots(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& body_rect,
    const PanelFrameState& frame,
    bool is_light,
    float alpha
) {
    int count = dock_tab_count(frame);
    if (!dc || !dwrite || alpha <= 0.02f || count <= 0 || frame.hide_page_dots) return;
    HeaderRects r = compute_header_rects(body_rect, frame);
    float m = std::clamp(frame.bottom_nav_morph, 0.0f, 1.0f);
    float pill_h = r.bottom_pill.bottom - r.bottom_pill.top;
    float cx = (r.bottom_pill.left + r.bottom_pill.right) * 0.5f;
    float cy = (r.bottom_pill.top + r.bottom_pill.bottom) * 0.5f;
    D2D1_ROUNDED_RECT rr{ r.bottom_pill, pill_h * 0.5f, pill_h * 0.5f };

    // Clear liquid-glass capsule (no opaque background slab — subtle glass tint, crisp top highlight, luminous rim)
    if (m > 0.02f) {
        float bg_t = std::clamp(m * 1.15f, 0.0f, 1.0f);
        winrt::com_ptr<ID2D1SolidColorBrush> tint, brd, sheen;
        dc->CreateSolidColorBrush(
            is_light ? D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.14f * bg_t * alpha)
                     : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.045f * bg_t * alpha),
            tint.put()
        );
        dc->CreateSolidColorBrush(
            is_light ? D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.15f * bg_t * alpha)
                     : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.22f * bg_t * alpha),
            brd.put()
        );
        dc->CreateSolidColorBrush(
            is_light ? D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.28f * bg_t * alpha)
                     : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.09f * bg_t * alpha),
            sheen.put()
        );
        if (tint) dc->FillRoundedRectangle(rr, tint.get());
        if (sheen) {
            D2D1_RECT_F top_hl = D2D1::RectF(
                r.bottom_pill.left + 1.5f,
                r.bottom_pill.top + 1.0f,
                r.bottom_pill.right - 1.5f,
                r.bottom_pill.top + pill_h * 0.44f
            );
            dc->FillRoundedRectangle(D2D1::RoundedRect(top_hl, pill_h * 0.42f, pill_h * 0.42f), sheen.get());
        }
        if (brd) dc->DrawRoundedRectangle(rr, brd.get(), 1.0f);
    }

    // 1. Dots layer: gently fades & compresses inward toward bottom-center during m in [0.0, 0.36]
    if (m < 0.38f) {
        float dot_t = std::clamp(1.0f - (m / 0.36f), 0.0f, 1.0f);
        float dot_a = dot_t * dot_t * alpha;
        float dot_scale = 0.86f + 0.14f * dot_t;
        float total_w = 16.0f + std::max(0, count - 1) * 11.0f;
        float x = cx - (total_w * dot_scale) * 0.5f;
        float dot_cy = body_rect.bottom - 10.0f;
        winrt::com_ptr<ID2D1SolidColorBrush> act_br, inact_br;
        dc->CreateSolidColorBrush(D2D1::ColorF(0.22f, 0.51f, 0.96f, dot_a), act_br.put());
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.25f * dot_a) : D2D1::ColorF(1, 1, 1, 0.48f * dot_a), inact_br.put());
        for (int i = 0; i < count; ++i) {
            bool cur = is_dock_tab_active(frame, dock_tab_id_at(frame, i));
            float dw = (cur ? 16.0f : 5.0f) * dot_scale;
            float dh = 5.0f * dot_scale;
            auto* b = cur ? act_br.get() : inact_br.get();
            if (b) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x, dot_cy - dh * 0.5f, x + dw, dot_cy + dh * 0.5f), dh * 0.5f, dh * 0.5f), b);
            }
            x += dw + 6.0f * dot_scale;
        }
    }

    // 2. Icon Navbar layer: clipped cleanly inside the growing pill & blooms smoothly outward from bottom-center!
    if (m > 0.16f) {
        float nav_t = std::clamp((m - 0.16f) / 0.84f, 0.0f, 1.0f);
        float smooth_t = nav_t * nav_t * (3.0f - 2.0f * nav_t);
        float nav_a = smooth_t * alpha;
        float icon_scale = 0.78f + 0.22f * smooth_t;

        winrt::com_ptr<ID2D1Factory> factory;
        dc->GetFactory(factory.put());
        winrt::com_ptr<ID2D1RoundedRectangleGeometry> pill_geo;
        bool clipped = false;
        if (factory && SUCCEEDED(factory->CreateRoundedRectangleGeometry(rr, pill_geo.put()))) {
            dc->PushLayer(D2D1::LayerParameters(D2D1::InfiniteRect(), pill_geo.get()), nullptr);
            clipped = true;
        }

        D2D1_MATRIX_3X2_F prev_xf{};
        dc->GetTransform(&prev_xf);
        D2D1::Matrix3x2F bloom_xf = D2D1::Matrix3x2F::Scale(icon_scale, icon_scale, D2D1::Point2F(cx, r.bottom_pill.bottom - 8.0f));
        dc->SetTransform(bloom_xf * prev_xf);

        float full_nav_w = static_cast<float>(count) * 32.0f + 16.0f;
        float x = cx - full_nav_w * 0.5f + 8.0f;
        for (int i = 0; i < count; ++i) {
            int tab_id = dock_tab_id_at(frame, i);
            bool cur = is_dock_tab_active(frame, tab_id);
            bool hov = (frame.hovered_nav_tab == tab_id);
            D2D1_RECT_F btn = D2D1::RectF(x, cy - 14.0f, x + 28.0f, cy + 14.0f);
            if (cur || hov) {
                winrt::com_ptr<ID2D1SolidColorBrush> b;
                D2D1_COLOR_F col = cur
                    ? D2D1::ColorF(0.22f, 0.51f, 0.96f, nav_a)
                    : (is_light ? D2D1::ColorF(0, 0, 0, 0.08f * nav_a) : D2D1::ColorF(1, 1, 1, 0.16f * nav_a));
                if (SUCCEEDED(dc->CreateSolidColorBrush(col, b.put()))) {
                    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x + 14.0f, cy), 14.0f, 14.0f), b.get());
                }
            }
            D2D1_COLOR_F ic_col = cur
                ? D2D1::ColorF(1, 1, 1, nav_a)
                : (is_light ? D2D1::ColorF(0.18f, 0.20f, 0.26f, 0.90f * nav_a) : D2D1::ColorF(1, 1, 1, 0.88f * nav_a));
            draw_tab_glyph(dc, tab_id, btn, ic_col);
            x += 32.0f;
        }

        dc->SetTransform(prev_xf);
        if (clipped) dc->PopLayer();
    }
}

PanelFrameHitResult hit_test_notch_panel_frame(
    const D2D1_RECT_F& body_rect,
    const PanelFrameState& frame,
    float x_dip,
    float y_dip
) {
    HeaderRects r = compute_header_rects(body_rect, frame);
    PanelFrameHitResult res{};
    if (pt_in_r(r.status_rc, x_dip, y_dip)) { res.zone = PanelFrameHitZone::StatusBar; return res; }
    if (!frame.hide_title_bar) {
        if (pt_in_r(r.btn_prev, x_dip, y_dip)) { res.zone = PanelFrameHitZone::PrevTab; return res; }
        if (pt_in_r(r.btn_notif, x_dip, y_dip)) { res.zone = PanelFrameHitZone::Notifications; return res; }
        if ((frame.show_settings_button || frame.settings_active) && pt_in_r(r.btn_settings, x_dip, y_dip)) { res.zone = PanelFrameHitZone::Settings; return res; }
        if (pt_in_r(r.btn_next, x_dip, y_dip)) { res.zone = PanelFrameHitZone::NextTab; return res; }
        if (pt_in_r(r.title_row, x_dip, y_dip)) { res.zone = PanelFrameHitZone::TitleBar; return res; }
    }

    if (frame.hide_page_dots) return res;
    int count = dock_tab_count(frame);
    if (count <= 0) return res;
    float cx = (body_rect.left + body_rect.right) * 0.5f;
    float full_nav_w = static_cast<float>(count) * 32.0f + 16.0f;
    float m = std::clamp(frame.bottom_nav_morph, 0.0f, 1.0f);
    float nav_top_y = body_rect.bottom - (22.0f + kNotchNavbarExpandHeight * m);
    D2D1_RECT_F nav_hit = frame.bottom_nav_hovered
        ? D2D1::RectF(cx - full_nav_w * 0.5f - 10.0f, nav_top_y, cx + full_nav_w * 0.5f + 10.0f, body_rect.bottom)
        : D2D1::RectF(r.bottom_pill.left - 14.0f, body_rect.bottom - 22.0f, r.bottom_pill.right + 14.0f, body_rect.bottom);
    if (pt_in_r(nav_hit, x_dip, y_dip)) {
        res.zone = PanelFrameHitZone::BottomNavbar;
        if (frame.bottom_nav_morph > 0.35f) {
            float x = cx - full_nav_w * 0.5f + 8.0f;
            for (int i = 0; i < count; ++i) {
                if (x_dip >= x - 2.0f && x_dip <= x + 30.0f) {
                    res.zone = PanelFrameHitZone::BottomNavTab;
                    res.tab_index = dock_tab_id_at(frame, i);
                    return res;
                }
                x += 32.0f;
            }
        }
        return res;
    }
    return res;
}

} // namespace gili
