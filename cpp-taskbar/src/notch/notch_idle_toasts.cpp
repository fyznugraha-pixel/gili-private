#include "notch/notch_idle_overlays.h"
#include "core/i18n.h"
#include "notch/notch_app_logos.h"
#include "notch/notch_idle_glyphs.h"
#include "notch/notch_lucide_icons.h"
#include "notch/notch_notif_banner.h"

#include <winrt/base.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace gili {

namespace {

std::wstring utf8_to_wide_toast(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return {};
    std::wstring out(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), out.data(), n);
    return out;
}

bool pt_in_toast_rc(const D2D1_RECT_F& r, float x, float y) {
    return x >= r.left && x <= r.right && y >= r.top && y <= r.bottom;
}

void draw_streak_chip(ID2D1DeviceContext* dc, IDWriteFactory* dwrite, float x, float y, int streak, bool is_light, float alpha) {
    D2D1_RECT_F chip = D2D1::RectF(x, y, x + 32.0f, y + 15.0f);
    winrt::com_ptr<ID2D1SolidColorBrush> bg;
    D2D1_COLOR_F bg_col = is_light ? D2D1::ColorF(0.92f, 0.35f, 0.05f, 0.12f * alpha) : D2D1::ColorF(0.98f, 0.57f, 0.24f, 0.18f * alpha);
    D2D1_COLOR_F fg_col = is_light ? D2D1::ColorF(0.76f, 0.25f, 0.05f, alpha) : D2D1::ColorF(0.98f, 0.57f, 0.24f, alpha);
    if (SUCCEEDED(dc->CreateSolidColorBrush(bg_col, bg.put())) && bg) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(chip, 4.5f, 4.5f), bg.get());
    }
    draw_lucide_icon(dc, LucideIcon::Flame, x + 8.5f, y + 7.5f, 9.5f, fg_col, 2.0f);
    draw_notch_text(dc, dwrite, std::to_wstring(streak), L"Segoe UI", 9.5f, DWRITE_FONT_WEIGHT_BOLD,
        D2D1::RectF(x + 14.0f, y, chip.right - 2.0f, chip.bottom), fg_col, DWRITE_TEXT_ALIGNMENT_CENTER);
}

void draw_pill_btn(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& rc,
    const std::wstring& label,
    D2D1_COLOR_F bg_col,
    D2D1_COLOR_F border_col,
    D2D1_COLOR_F text_col,
    float radius,
    float font_size,
    DWRITE_FONT_WEIGHT weight,
    bool hovered
) {
    D2D1_COLOR_F fill = bg_col;
    if (hovered && fill.a > 0.01f) {
        fill.a = std::min(1.0f, fill.a * 1.12f);
    } else if (hovered && fill.a <= 0.01f) {
        fill = D2D1::ColorF(1, 1, 1, 0.08f);
    }
    winrt::com_ptr<ID2D1SolidColorBrush> bg_br, brd_br;
    if (fill.a > 0.005f && SUCCEEDED(dc->CreateSolidColorBrush(fill, bg_br.put())) && bg_br) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(rc, radius, radius), bg_br.get());
    }
    if (border_col.a > 0.005f && SUCCEEDED(dc->CreateSolidColorBrush(border_col, brd_br.put())) && brd_br) {
        dc->DrawRoundedRectangle(D2D1::RoundedRect(rc, radius, radius), brd_br.get(), 1.0f);
    }
    draw_notch_text(dc, dwrite, label, L"Segoe UI", font_size, weight, rc, text_col);
}

} // namespace

void draw_notch_uniform_hud_pill(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& body_rect,
    const NotchHudState& hud,
    bool is_light,
    float alpha
) {
    if (!dc || !dwrite || hud.kind == NotchHudKind::None || alpha <= 0.02f) return;
    float cy = (body_rect.top + body_rect.bottom) * 0.5f;
    float pad_x = 14.0f;

    // Exact 1:1 UniformHudPill (NotchNotifications.tsx:99-182)
    D2D1_COLOR_F bar_col = D2D1::ColorF(0.22f, 0.51f, 0.96f, alpha); // #3882F6 Volume blue
    LucideIcon icon = hud.muted ? LucideIcon::VolumeX : LucideIcon::Volume2;
    if (hud.kind == NotchHudKind::Brightness) {
        bar_col = D2D1::ColorF(0.98f, 0.75f, 0.14f, alpha); // amber-400
        icon = LucideIcon::Sun;
    } else if (hud.kind == NotchHudKind::Battery) {
        bar_col = (hud.level <= 20)
            ? D2D1::ColorF(0.96f, 0.25f, 0.37f, alpha)
            : (is_light ? D2D1::ColorF(0.02f, 0.47f, 0.34f, alpha) : D2D1::ColorF(0.20f, 0.78f, 0.35f, alpha));
        icon = (hud.level >= 99) ? LucideIcon::BatteryCharging : LucideIcon::Battery;
    } else if (hud.muted) {
        bar_col = D2D1::ColorF(0.96f, 0.25f, 0.37f, alpha);
    }

    // 32x32 rounded-[10px] icon box
    D2D1_RECT_F ico_box = D2D1::RectF(body_rect.left + pad_x, cy - 16.0f, body_rect.left + pad_x + 32.0f, cy + 16.0f);
    D2D1_COLOR_F box_bg = bar_col;
    box_bg.a = 0.16f * alpha;
    winrt::com_ptr<ID2D1SolidColorBrush> box_br;
    if (SUCCEEDED(dc->CreateSolidColorBrush(box_bg, box_br.put())) && box_br) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(ico_box, 10.0f, 10.0f), box_br.get());
    }
    draw_lucide_icon(dc, icon, (ico_box.left + ico_box.right) * 0.5f, cy, 16.5f, bar_col, 2.0f);

    // Right percentage readout
    D2D1_COLOR_F fg = is_light ? D2D1::ColorF(0.11f, 0.11f, 0.12f, alpha) : D2D1::ColorF(1, 1, 1, alpha);
    std::wstring pct_w = hud.muted ? L"0%" : (std::to_wstring(std::clamp(hud.level, 0, 100)) + L"%");
    D2D1_COLOR_F pct_col = (hud.kind == NotchHudKind::Battery) ? bar_col : fg;
    draw_notch_text(dc, dwrite, pct_w, L"Segoe UI", 13.0f, DWRITE_FONT_WEIGHT_BOLD,
        D2D1::RectF(body_rect.right - 52.0f, body_rect.top, body_rect.right - pad_x, body_rect.bottom),
        pct_col, DWRITE_TEXT_ALIGNMENT_TRAILING);

    // Center title + smooth 6px progress bar
    float ml = ico_box.right + 10.0f;
    float mr = body_rect.right - 56.0f;
    if (mr > ml + 20.0f) {
        std::wstring lbl = utf8_to_wide_toast(hud.label.empty() ? tr("Volume", "Volume") : hud.label);
        draw_notch_text(dc, dwrite, lbl, L"Segoe UI", 12.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(ml, cy - 15.0f, mr, cy + 1.0f), fg, DWRITE_TEXT_ALIGNMENT_LEADING);

        D2D1_RECT_F trk = D2D1::RectF(ml, cy + 5.0f, mr, cy + 11.0f);
        winrt::com_ptr<ID2D1SolidColorBrush> trk_br, fill_br;
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.10f * alpha) : D2D1::ColorF(1, 1, 1, 0.15f * alpha), trk_br.put());
        dc->CreateSolidColorBrush(bar_col, fill_br.put());
        if (trk_br) dc->FillRoundedRectangle(D2D1::RoundedRect(trk, 3.0f, 3.0f), trk_br.get());
        float ratio = hud.muted ? 0.0f : std::clamp(static_cast<float>(hud.level) / 100.0f, 0.0f, 1.0f);
        float fw = (mr - ml) * ratio;
        if (fill_br && fw > 1.0f) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(ml, trk.top, ml + fw, trk.bottom), 3.0f, 3.0f), fill_br.get());
        }
    }
}

void draw_notch_greeting_notif(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& body_rect,
    const NotchIdleNotifState& notif,
    ID2D1Bitmap1* logo_video_bmp,
    bool is_light,
    float alpha
) {
    if (!dc || !dwrite || alpha <= 0.02f) return;
    float cy = (body_rect.top + body_rect.bottom) * 0.5f;
    float bw = body_rect.right - body_rect.left;

    // 1:1 GreetingNotification.tsx: 50x50 circular Gili logo animation gliding from center (stage 1) -> left pl-3.5 (stage 2)
    float radius = 25.0f;
    float center_cx = (body_rect.left + body_rect.right) * 0.5f;
    float left_cx = body_rect.left + 14.0f + radius; // pl-3.5 (14px) + 25px radius
    float expand_t = notif.greeting_expanded ? std::clamp(notif.greeting_expand_t, 0.0f, 1.0f) : 0.0f;
    float width_prog = std::clamp((bw - 76.0f) / 110.0f, 0.0f, 1.0f);
    float glide = notif.greeting_expanded ? std::max(width_prog, expand_t) : 0.0f;
    float logo_cx = center_cx + (left_cx - center_cx) * glide;

    D2D1_ELLIPSE logo_ell = D2D1::Ellipse(D2D1::Point2F(logo_cx, cy), radius, radius);
    bool drew_video = false;
    if (logo_video_bmp) {
        D2D1_BITMAP_BRUSH_PROPERTIES1 bbp = D2D1::BitmapBrushProperties1(
            D2D1_EXTEND_MODE_CLAMP, D2D1_EXTEND_MODE_CLAMP, D2D1_INTERPOLATION_MODE_LINEAR
        );
        winrt::com_ptr<ID2D1BitmapBrush1> vbr;
        if (SUCCEEDED(dc->CreateBitmapBrush(logo_video_bmp, &bbp, nullptr, vbr.put())) && vbr) {
            D2D1_SIZE_F bsz = logo_video_bmp->GetSize();
            float sc = (radius * 2.0f * 1.05f) / std::max(1.0f, std::min(bsz.width, bsz.height));
            D2D1::Matrix3x2F xf =
                D2D1::Matrix3x2F::Translation(-bsz.width * 0.5f, -bsz.height * 0.5f) *
                D2D1::Matrix3x2F::Scale(sc, sc) *
                D2D1::Matrix3x2F::Translation(logo_cx, cy);
            vbr->SetTransform(xf);
            vbr->SetOpacity(alpha);
            dc->FillEllipse(logo_ell, vbr.get());
            drew_video = true;
        }
    }
    if (!drew_video) {
        // Fallback Gili emblem only if MP4 asset is missing (never Sun/Moon)
        winrt::com_ptr<ID2D1SolidColorBrush> bg_br, fg_br;
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.11f, 0.11f, 0.13f, alpha) : D2D1::ColorF(1, 1, 1, 0.10f * alpha), bg_br.put());
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(1, 1, 1, alpha) : D2D1::ColorF(1, 1, 1, 0.94f * alpha), fg_br.put());
        if (bg_br) dc->FillEllipse(logo_ell, bg_br.get());
        draw_notch_text(dc, dwrite, L"G", L"Segoe UI", 22.0f, DWRITE_FONT_WEIGHT_BOLD,
            D2D1::RectF(logo_cx - radius, cy - radius, logo_cx + radius, cy + radius),
            is_light ? D2D1::ColorF(1, 1, 1, alpha) : D2D1::ColorF(1, 1, 1, 0.94f * alpha));
    }

    // Stage 2 text reveal: initial={{ opacity: 0, x: -16 }} -> animate={{ opacity: 1, x: 0 }} (350ms ease-out)
    if (notif.greeting_expanded && expand_t > 0.01f && bw > 118.0f) {
        float inv = 1.0f - expand_t;
        float text_ease = 1.0f - inv * inv * inv;
        float slide_x = -16.0f * (1.0f - text_ease);
        float ta = alpha * text_ease;

        D2D1_COLOR_F accent = notif.is_night
            ? (is_light ? D2D1::ColorF(0.31f, 0.27f, 0.90f, ta) : D2D1::ColorF(0.51f, 0.55f, 0.97f, ta))
            : (is_light ? D2D1::ColorF(0.85f, 0.47f, 0.02f, ta) : D2D1::ColorF(0.98f, 0.75f, 0.14f, ta));
        D2D1_COLOR_F fg = is_light ? D2D1::ColorF(0.11f, 0.11f, 0.12f, ta) : D2D1::ColorF(1, 1, 1, ta);

        float tl = left_cx + radius + 12.0f + slide_x; // gap-3 (12px) right of 50x50 Gili logo
        float tr_x = body_rect.right - 20.0f;
        if (tr_x > tl + 16.0f) {
            std::string sal = notif.body.empty()
                ? (notif.is_night ? tr("SELAMAT MALAM", "GOOD EVENING") : tr("SELAMAT SIANG", "GOOD DAY"))
                : notif.body;
            std::string clean_sal;
            for (char c : sal) {
                if (c == '!' || c == '.' || c == ',') continue;
                clean_sal.push_back((c >= 'a' && c <= 'z') ? static_cast<char>(c - 'a' + 'A') : c);
            }
            std::string uname = notif.title.empty() ? tr("Selamat datang", "Welcome back") : notif.title;
            if (uname.size() >= 4 && (uname.rfind("Hi, ", 0) == 0 || uname.rfind("hi, ", 0) == 0)) {
                uname = uname.substr(4);
            }

            dc->PushAxisAlignedClip(D2D1::RectF(left_cx + radius + 4.0f, body_rect.top, body_rect.right - 8.0f, body_rect.bottom), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
            draw_notch_text(dc, dwrite, utf8_to_wide_toast(clean_sal), L"Segoe UI", 10.0f, DWRITE_FONT_WEIGHT_BOLD,
                D2D1::RectF(tl, cy - 14.0f, tr_x, cy - 1.0f), accent, DWRITE_TEXT_ALIGNMENT_LEADING);
            draw_notch_text(dc, dwrite, utf8_to_wide_toast(uname), L"Segoe UI", 13.5f, DWRITE_FONT_WEIGHT_BOLD,
                D2D1::RectF(tl, cy + 0.5f, tr_x, cy + 16.0f), fg, DWRITE_TEXT_ALIGNMENT_LEADING);
            dc->PopAxisAlignedClip();
        }
    }
}

void draw_notch_idle_notif_banner(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& body_rect,
    const NotchIdleNotifState& notif,
    bool is_light,
    float alpha,
    const NotchIdleOverlayInteraction* inter
) {
    if (!dc || !dwrite || notif.kind == NotchIdleNotifKind::None || alpha <= 0.02f) return;
    NotchNotifBannerLayout layout = compute_notch_notif_banner_layout(notif, dwrite);
    float cy = (body_rect.top + (body_rect.bottom - layout.bottom_reserve)) * 0.5f;
    float icon_half = layout.icon_size * 0.5f;

    D2D1_RECT_F ico_rc = D2D1::RectF(
        body_rect.left + layout.pad_left,
        cy - icon_half,
        body_rect.left + layout.pad_left + layout.icon_size,
        cy + icon_half
    );
    if (!notif.app_name.empty()) {
        draw_notch_app_logo_box(dc, ico_rc, 10.0f, notif.app_name, "message", false, alpha, true);
    } else {
        D2D1_COLOR_F accent = D2D1::ColorF(0.22f, 0.51f, 0.96f, alpha);
        LucideIcon ic = LucideIcon::Bell;
        if (notif.kind == NotchIdleNotifKind::Clipboard) {
            accent = D2D1::ColorF(0.20f, 0.83f, 0.60f, alpha);
            ic = LucideIcon::ClipboardList;
        } else if (notif.kind == NotchIdleNotifKind::Device) {
            accent = D2D1::ColorF(0.38f, 0.65f, 0.98f, alpha);
            ic = LucideIcon::Bluetooth;
        } else if (notif.kind == NotchIdleNotifKind::Reminder) {
            accent = D2D1::ColorF(0.98f, 0.60f, 0.16f, alpha);
            ic = LucideIcon::ListTodo;
        } else if (notif.kind == NotchIdleNotifKind::Message) {
            accent = D2D1::ColorF(0.15f, 0.83f, 0.40f, alpha);
            ic = LucideIcon::MessageSquareQuote;
        }
        D2D1_COLOR_F box_bg = accent;
        box_bg.a = 0.16f * alpha;
        winrt::com_ptr<ID2D1SolidColorBrush> br;
        if (SUCCEEDED(dc->CreateSolidColorBrush(box_bg, br.put())) && br) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(ico_rc, 10.0f, 10.0f), br.get());
        }
        draw_lucide_icon(dc, ic, (ico_rc.left + ico_rc.right) * 0.5f, cy, 16.0f, accent, 2.0f);
    }

    D2D1_COLOR_F fg = is_light ? D2D1::ColorF(0.11f, 0.11f, 0.12f, alpha) : D2D1::ColorF(1, 1, 1, alpha);
    D2D1_COLOR_F sub = is_light ? D2D1::ColorF(0.36f, 0.38f, 0.44f, alpha) : D2D1::ColorF(0.65f, 0.66f, 0.70f, alpha);
    D2D1_COLOR_F green = is_light ? D2D1::ColorF(0.02f, 0.47f, 0.34f, alpha) : D2D1::ColorF(0.20f, 0.78f, 0.35f, alpha);

    draw_notch_notif_banner_text(dc, dwrite, body_rect, layout, fg, notif.compact_pill ? green : sub);

    // Right-side sleek action buttons: [Open App] (for live app messages) + [Dismiss]
    if (notif.has_banner_dismiss()) {
        const float btn_sz = 24.0f;
        const float btn_r = btn_sz * 0.5f;
        D2D1_RECT_F dis_rc = D2D1::RectF(
            body_rect.right - 12.0f - btn_sz,
            cy - btn_r,
            body_rect.right - 12.0f,
            cy + btn_r
        );
        bool h_dis = (inter && inter->hovered == NotchIdleOverlayHitZone::NotifDismissBtn);
        D2D1_COLOR_F dis_bg = h_dis
            ? (is_light ? D2D1::ColorF(0, 0, 0, 0.12f * alpha) : D2D1::ColorF(1, 1, 1, 0.16f * alpha))
            : (is_light ? D2D1::ColorF(0, 0, 0, 0.05f * alpha) : D2D1::ColorF(1, 1, 1, 0.07f * alpha));
        D2D1_COLOR_F dis_fg = h_dis ? fg : sub;
        winrt::com_ptr<ID2D1SolidColorBrush> db;
        if (SUCCEEDED(dc->CreateSolidColorBrush(dis_bg, db.put())) && db) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(dis_rc, btn_r, btn_r), db.get());
        }
        draw_lucide_icon(dc, LucideIcon::X, (dis_rc.left + dis_rc.right) * 0.5f, cy, 11.5f, dis_fg, 2.0f);

        if (notif.has_banner_open_app()) {
            D2D1_RECT_F open_rc = D2D1::RectF(
                dis_rc.left - 6.0f - btn_sz,
                cy - btn_r,
                dis_rc.left - 6.0f,
                cy + btn_r
            );
            bool h_open = (inter && inter->hovered == NotchIdleOverlayHitZone::NotifOpenAppBtn);
            D2D1_COLOR_F open_bg = h_open
                ? (is_light ? D2D1::ColorF(0.11f, 0.31f, 0.85f, 0.16f * alpha) : D2D1::ColorF(0.38f, 0.65f, 0.98f, 0.22f * alpha))
                : (is_light ? D2D1::ColorF(0, 0, 0, 0.05f * alpha) : D2D1::ColorF(1, 1, 1, 0.07f * alpha));
            D2D1_COLOR_F open_fg = h_open
                ? (is_light ? D2D1::ColorF(0.11f, 0.31f, 0.85f, alpha) : D2D1::ColorF(0.58f, 0.77f, 0.99f, alpha))
                : sub;
            winrt::com_ptr<ID2D1SolidColorBrush> ob;
            if (SUCCEEDED(dc->CreateSolidColorBrush(open_bg, ob.put())) && ob) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(open_rc, btn_r, btn_r), ob.get());
            }
            draw_lucide_icon(dc, LucideIcon::ExternalLink, (open_rc.left + open_rc.right) * 0.5f, cy, 11.5f, open_fg, 2.0f);
        }
    }

    // Subtle bottom auto-dismiss progress hairline
    if (notif.expires_at_ms > notif.created_ms && notif.duration_ms > 0) {
        uint64_t now = GetTickCount64();
        float rem = (now < notif.expires_at_ms)
            ? std::clamp(static_cast<float>(notif.expires_at_ms - now) / static_cast<float>(notif.duration_ms), 0.0f, 1.0f)
            : 0.0f;
        float bar_l = body_rect.left + 22.0f;
        float bar_r = body_rect.right - 22.0f;
        float fw = (bar_r - bar_l) * rem;
        if (fw > 2.0f) {
            winrt::com_ptr<ID2D1SolidColorBrush> pbr;
            D2D1_COLOR_F pcol = is_light ? D2D1::ColorF(0, 0, 0, 0.14f * alpha) : D2D1::ColorF(1, 1, 1, 0.18f * alpha);
            if (SUCCEEDED(dc->CreateSolidColorBrush(pcol, pbr.put())) && pbr) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(bar_l, body_rect.bottom - 3.5f, bar_l + fw, body_rect.bottom - 1.5f), 1.0f, 1.0f), pbr.get());
            }
        }
    }
}

void draw_notch_water_toast(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& body_rect,
    const NotchWaterToastState& toast,
    const NotchWaterState& water,
    const NotchIdleOverlayInteraction& inter,
    bool is_light,
    float alpha
) {
    if (!dc || !dwrite || toast.kind == NotchWaterToastKind::None || alpha <= 0.02f) return;
    float cy = (body_rect.top + body_rect.bottom) * 0.5f;
    float pad_x = 14.0f;

    D2D1_COLOR_F sky = is_light ? D2D1::ColorF(0.01f, 0.52f, 0.78f, alpha) : D2D1::ColorF(0.22f, 0.74f, 0.97f, alpha);
    D2D1_COLOR_F orange = D2D1::ColorF(0.98f, 0.57f, 0.24f, alpha);
    D2D1_COLOR_F fg = is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, alpha) : D2D1::ColorF(1, 1, 1, alpha);
    D2D1_COLOR_F sub = is_light ? D2D1::ColorF(0.28f, 0.33f, 0.40f, alpha) : D2D1::ColorF(0.63f, 0.63f, 0.67f, alpha);
    D2D1_COLOR_F brd_col = is_light ? D2D1::ColorF(0.80f, 0.82f, 0.86f, alpha) : D2D1::ColorF(0.16f, 0.16f, 0.19f, alpha);

    int total_ml = water_today_total_ml(water);
    int target_ml = std::max(500, water.settings.daily_target_ml);
    int streak_thresh_ml = (target_ml * water.settings.streak_threshold_pct) / 100;
    int rem_streak = std::max(0, streak_thresh_ml - total_ml);
    int cup_ml = std::max(50, water.settings.default_cup_ml);

    if (toast.kind == NotchWaterToastKind::TimeToDrink) {
        // 440x70 — Sky droplet icon | WAKTUNYA MINUM + streak | [+250 ml] [Tunda 10m]
        D2D1_RECT_F ico = D2D1::RectF(body_rect.left + pad_x, cy - 16.0f, body_rect.left + pad_x + 32.0f, cy + 16.0f);
        winrt::com_ptr<ID2D1SolidColorBrush> ibg;
        if (SUCCEEDED(dc->CreateSolidColorBrush(D2D1::ColorF(sky.r, sky.g, sky.b, 0.16f * alpha), ibg.put())) && ibg) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(ico, 10.0f, 10.0f), ibg.get());
        }
        draw_lucide_icon(dc, LucideIcon::Droplet, (ico.left + ico.right) * 0.5f, cy, 16.0f, sky, 2.2f);

        D2D1_RECT_F sec_rc = D2D1::RectF(body_rect.right - 78.0f, cy - 14.0f, body_rect.right - pad_x, cy + 14.0f);
        D2D1_RECT_F pri_rc = D2D1::RectF(sec_rc.left - 74.0f, cy - 14.0f, sec_rc.left - 6.0f, cy + 14.0f);

        draw_pill_btn(dc, dwrite, pri_rc, L"+" + std::to_wstring(cup_ml) + L" ml",
            sky, D2D1::ColorF(0, 0, 0, 0), is_light ? D2D1::ColorF(1, 1, 1, alpha) : D2D1::ColorF(0.02f, 0.13f, 0.18f, alpha),
            14.0f, 11.0f, DWRITE_FONT_WEIGHT_BOLD, inter.hovered == NotchIdleOverlayHitZone::WaterPrimaryBtn);
        draw_pill_btn(dc, dwrite, sec_rc, trw(L"Tunda 10m", L"Snooze 10m"),
            D2D1::ColorF(0, 0, 0, 0), brd_col, fg,
            14.0f, 10.5f, DWRITE_FONT_WEIGHT_MEDIUM, inter.hovered == NotchIdleOverlayHitZone::WaterSecondaryBtn);

        float tl = ico.right + 10.0f;
        float tr_x = pri_rc.left - 8.0f;
        draw_notch_text(dc, dwrite, trw(L"WAKTUNYA MINUM", L"TIME TO DRINK"), L"Segoe UI", 9.0f, DWRITE_FONT_WEIGHT_BOLD,
            D2D1::RectF(tl, cy - 23.0f, tl + 94.0f, cy - 9.0f), sky, DWRITE_TEXT_ALIGNMENT_LEADING);
        draw_streak_chip(dc, dwrite, tl + 96.0f, cy - 23.5f, water.current_streak, is_light, alpha);

        static const char* kIntervalLabelsId[4] = { "1", "1,5", "2", "3" };
        static const char* kIntervalLabelsEn[4] = { "1", "1.5", "2", "3" };
        int iidx = std::clamp(water.settings.interval_idx, 0, 3);
        char l2[96]{};
        if (is_id_ui()) {
            std::snprintf(l2, sizeof(l2), "Sudah %s jam sejak minum terakhir", kIntervalLabelsId[iidx]);
        } else {
            std::snprintf(l2, sizeof(l2), "%s hr since your last drink", kIntervalLabelsEn[iidx]);
        }
        draw_notch_text(dc, dwrite, utf8_to_wide_toast(l2), L"Segoe UI", 12.0f, DWRITE_FONT_WEIGHT_BOLD,
            D2D1::RectF(tl, cy - 7.0f, tr_x, cy + 9.0f), fg, DWRITE_TEXT_ALIGNMENT_LEADING);

        char l3[64]{};
        std::snprintf(l3, sizeof(l3), tr("%d / %d ml hari ini", "%d / %d ml today"), total_ml, target_ml);
        draw_notch_text(dc, dwrite, utf8_to_wide_toast(l3), L"Segoe UI", 10.0f, DWRITE_FONT_WEIGHT_NORMAL,
            D2D1::RectF(tl, cy + 9.0f, tr_x, cy + 23.0f), sub, DWRITE_TEXT_ALIGNMENT_LEADING);
        return;
    }

    if (toast.kind == NotchWaterToastKind::Logged) {
        // 380x58 — Check icon | TERCATAT + streak | +250 ml · total + progress bar | [Urungkan]
        D2D1_RECT_F ico = D2D1::RectF(body_rect.left + pad_x, cy - 14.0f, body_rect.left + pad_x + 28.0f, cy + 14.0f);
        winrt::com_ptr<ID2D1SolidColorBrush> ibg;
        if (SUCCEEDED(dc->CreateSolidColorBrush(D2D1::ColorF(sky.r, sky.g, sky.b, 0.16f * alpha), ibg.put())) && ibg) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(ico, 8.0f, 8.0f), ibg.get());
        }
        draw_lucide_icon(dc, LucideIcon::Check, (ico.left + ico.right) * 0.5f, cy, 14.0f, sky, 2.6f);

        D2D1_RECT_F undo_rc = D2D1::RectF(body_rect.right - 68.0f, cy - 12.0f, body_rect.right - pad_x, cy + 12.0f);
        draw_pill_btn(dc, dwrite, undo_rc, trw(L"Urungkan", L"Undo"),
            D2D1::ColorF(0, 0, 0, 0), D2D1::ColorF(0, 0, 0, 0),
            inter.hovered == NotchIdleOverlayHitZone::WaterSecondaryBtn ? fg : sub,
            8.0f, 10.5f, DWRITE_FONT_WEIGHT_MEDIUM, inter.hovered == NotchIdleOverlayHitZone::WaterSecondaryBtn);

        float tl = ico.right + 10.0f;
        float tr_x = undo_rc.left - 8.0f;
        draw_notch_text(dc, dwrite, trw(L"TERCATAT", L"LOGGED"), L"Segoe UI", 9.0f, DWRITE_FONT_WEIGHT_BOLD,
            D2D1::RectF(tl, cy - 22.0f, tl + 56.0f, cy - 9.0f), sky, DWRITE_TEXT_ALIGNMENT_LEADING);
        draw_streak_chip(dc, dwrite, tl + 58.0f, cy - 23.0f, water.current_streak, is_light, alpha);

        char l2[96]{};
        std::snprintf(l2, sizeof(l2), tr("+%d ml · %d ml hari ini", "+%d ml · %d ml today"), toast.logged_amount_ml, total_ml);
        draw_notch_text(dc, dwrite, utf8_to_wide_toast(l2), L"Segoe UI", 12.0f, DWRITE_FONT_WEIGHT_BOLD,
            D2D1::RectF(tl, cy - 8.0f, tr_x, cy + 8.0f), fg, DWRITE_TEXT_ALIGNMENT_LEADING);

        // Mini progress bar + orange streak threshold marker
        D2D1_RECT_F bar = D2D1::RectF(tl, cy + 13.0f, tr_x, cy + 16.0f);
        winrt::com_ptr<ID2D1SolidColorBrush> trk_br, fill_br, mk_br;
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.89f, 0.91f, 0.93f, alpha) : D2D1::ColorF(0.12f, 0.12f, 0.15f, alpha), trk_br.put());
        dc->CreateSolidColorBrush(sky, fill_br.put());
        dc->CreateSolidColorBrush(orange, mk_br.put());
        if (trk_br) dc->FillRoundedRectangle(D2D1::RoundedRect(bar, 1.5f, 1.5f), trk_br.get());
        float frac = std::clamp(static_cast<float>(total_ml) / static_cast<float>(target_ml), 0.0f, 1.0f);
        if (fill_br && frac > 0.01f) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(bar.left, bar.top, bar.left + (bar.right - bar.left) * frac, bar.bottom), 1.5f, 1.5f), fill_br.get());
        }
        if (mk_br) {
            float mx = bar.left + (bar.right - bar.left) * (static_cast<float>(water.settings.streak_threshold_pct) / 100.0f);
            dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(mx - 1.0f, bar.top - 2.0f, mx + 1.0f, bar.bottom + 2.0f), 1.0f, 1.0f), mk_br.get());
        }
        return;
    }

    if (toast.kind == NotchWaterToastKind::StreakThreatened) {
        // 430x66 — Flame icon | STREAK TERANCAM | [+rem ml] [Bekukan]
        D2D1_RECT_F ico = D2D1::RectF(body_rect.left + pad_x, cy - 15.0f, body_rect.left + pad_x + 30.0f, cy + 15.0f);
        winrt::com_ptr<ID2D1SolidColorBrush> ibg;
        if (SUCCEEDED(dc->CreateSolidColorBrush(D2D1::ColorF(0.98f, 0.57f, 0.24f, 0.18f * alpha), ibg.put())) && ibg) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(ico, 9.0f, 9.0f), ibg.get());
        }
        draw_lucide_icon(dc, LucideIcon::Flame, (ico.left + ico.right) * 0.5f, cy, 16.0f, orange, 2.0f);

        D2D1_RECT_F sec_rc = D2D1::RectF(body_rect.right - 74.0f, cy - 14.0f, body_rect.right - pad_x, cy + 14.0f);
        D2D1_RECT_F pri_rc = D2D1::RectF(sec_rc.left - 78.0f, cy - 14.0f, sec_rc.left - 6.0f, cy + 14.0f);
        int quick_amt = rem_streak > 0 ? rem_streak : cup_ml;

        draw_pill_btn(dc, dwrite, pri_rc, L"+" + std::to_wstring(quick_amt) + L" ml",
            orange, D2D1::ColorF(0, 0, 0, 0), D2D1::ColorF(0.16f, 0.07f, 0.0f, alpha),
            14.0f, 11.0f, DWRITE_FONT_WEIGHT_BOLD, inter.hovered == NotchIdleOverlayHitZone::WaterPrimaryBtn);
        draw_pill_btn(dc, dwrite, sec_rc, trw(L"Bekukan", L"Freeze"),
            D2D1::ColorF(0, 0, 0, 0), brd_col, fg,
            14.0f, 10.5f, DWRITE_FONT_WEIGHT_MEDIUM, inter.hovered == NotchIdleOverlayHitZone::WaterSecondaryBtn);

        float tl = ico.right + 10.0f;
        float tr_x = pri_rc.left - 8.0f;
        draw_notch_text(dc, dwrite, trw(L"STREAK TERANCAM", L"STREAK AT RISK"), L"Segoe UI", 9.0f, DWRITE_FONT_WEIGHT_BOLD,
            D2D1::RectF(tl, cy - 22.0f, tl + 98.0f, cy - 9.0f), orange, DWRITE_TEXT_ALIGNMENT_LEADING);
        draw_streak_chip(dc, dwrite, tl + 100.0f, cy - 22.5f, water.current_streak, is_light, alpha);
        draw_notch_text(dc, dwrite, trw(L"Streak bisa putus malam ini", L"Streak may break tonight"), L"Segoe UI", 12.0f, DWRITE_FONT_WEIGHT_BOLD,
            D2D1::RectF(tl, cy - 7.0f, tr_x, cy + 9.0f), fg, DWRITE_TEXT_ALIGNMENT_LEADING);

        char l3[64]{};
        std::snprintf(l3, sizeof(l3), tr("Tinggal %d ml sebelum 21.00", "%d ml left before 21:00"), quick_amt);
        draw_notch_text(dc, dwrite, utf8_to_wide_toast(l3), L"Segoe UI", 10.0f, DWRITE_FONT_WEIGHT_NORMAL,
            D2D1::RectF(tl, cy + 9.0f, tr_x, cy + 22.0f), sub, DWRITE_TEXT_ALIGNMENT_LEADING);
        return;
    }

    // StreakIncreased (380x58)
    D2D1_RECT_F ico = D2D1::RectF(body_rect.left + pad_x, cy - 14.0f, body_rect.left + pad_x + 28.0f, cy + 14.0f);
    winrt::com_ptr<ID2D1SolidColorBrush> ibg;
    if (SUCCEEDED(dc->CreateSolidColorBrush(orange, ibg.put())) && ibg) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(ico, 8.0f, 8.0f), ibg.get());
    }
    draw_notch_text(dc, dwrite, std::to_wstring(water.current_streak), L"Segoe UI", 14.5f, DWRITE_FONT_WEIGHT_BLACK,
        ico, D2D1::ColorF(0.16f, 0.07f, 0.0f, alpha));

    D2D1_RECT_F view_rc = D2D1::RectF(body_rect.right - 66.0f, cy - 13.0f, body_rect.right - pad_x, cy + 13.0f);
    draw_pill_btn(dc, dwrite, view_rc, trw(L"Lihat", L"View"),
        D2D1::ColorF(0, 0, 0, 0), brd_col, fg,
        13.0f, 11.0f, DWRITE_FONT_WEIGHT_MEDIUM, inter.hovered == NotchIdleOverlayHitZone::WaterPrimaryBtn);

    float tl = ico.right + 10.0f;
    float tr_x = view_rc.left - 8.0f;
    draw_notch_text(dc, dwrite, trw(L"STREAK BERTAMBAH", L"STREAK EXTENDED"), L"Segoe UI", 9.0f, DWRITE_FONT_WEIGHT_BOLD,
        D2D1::RectF(tl, cy - 20.0f, tr_x, cy - 8.0f), orange, DWRITE_TEXT_ALIGNMENT_LEADING);
    char l2[64]{};
    std::snprintf(l2, sizeof(l2), tr("%d hari beruntun!", "%d day streak!"), water.current_streak);
    draw_notch_text(dc, dwrite, utf8_to_wide_toast(l2), L"Segoe UI", 12.0f, DWRITE_FONT_WEIGHT_BOLD,
        D2D1::RectF(tl, cy - 7.0f, tr_x, cy + 8.0f), fg, DWRITE_TEXT_ALIGNMENT_LEADING);
    char l3[96]{};
    std::snprintf(l3, sizeof(l3), tr("Target %d ml tercapai. Rekor %d hari.", "%d ml goal met. Best: %d days."), target_ml, std::max(water.best_streak, water.current_streak));
    draw_notch_text(dc, dwrite, utf8_to_wide_toast(l3), L"Segoe UI", 10.0f, DWRITE_FONT_WEIGHT_NORMAL,
        D2D1::RectF(tl, cy + 8.0f, tr_x, cy + 21.0f), sub, DWRITE_TEXT_ALIGNMENT_LEADING);
}

float measure_toast_text_width(
    IDWriteFactory* dwrite,
    const std::wstring& text,
    float font_size,
    DWRITE_FONT_WEIGHT weight
) {
    if (!dwrite || text.empty()) return 0.0f;
    float scaled_size = (font_size >= 9.0f) ? (font_size * notch_get_global_font_scale()) : font_size;
    winrt::com_ptr<IDWriteTextFormat> fmt;
    if (FAILED(dwrite->CreateTextFormat(L"Segoe UI", nullptr, weight, DWRITE_FONT_STYLE_NORMAL,
            DWRITE_FONT_STRETCH_NORMAL, scaled_size, L"en-us", fmt.put())) || !fmt) {
        return static_cast<float>(text.size()) * font_size * 0.55f;
    }
    fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    winrt::com_ptr<IDWriteTextLayout> layout;
    if (FAILED(dwrite->CreateTextLayout(text.c_str(), static_cast<UINT32>(text.size()),
            fmt.get(), 600.0f, 40.0f, layout.put())) || !layout) {
        return static_cast<float>(text.size()) * font_size * 0.55f;
    }
    DWRITE_TEXT_METRICS m{};
    if (FAILED(layout->GetMetrics(&m))) {
        return static_cast<float>(text.size()) * font_size * 0.55f;
    }
    return m.widthIncludingTrailingWhitespace;
}

struct PrayerPreReminderLayout {
    D2D1_RECT_F icon_rc{};
    D2D1_RECT_F pri_rc{};
    D2D1_RECT_F sec_rc{};
    float text_left = 0.0f;
    float text_right = 0.0f;
    float cy = 0.0f;
};

PrayerPreReminderLayout compute_prayer_pre_layout(const D2D1_RECT_F& body_rect) {
    PrayerPreReminderLayout l{};
    l.cy = (body_rect.top + body_rect.bottom) * 0.5f;
    float pad_x = 14.0f;
    l.icon_rc = D2D1::RectF(body_rect.left + pad_x, l.cy - 17.0f, body_rect.left + pad_x + 34.0f, l.cy + 17.0f);
    l.sec_rc = D2D1::RectF(body_rect.right - 52.0f - pad_x, l.cy - 13.0f, body_rect.right - pad_x, l.cy + 13.0f);
    l.pri_rc = D2D1::RectF(l.sec_rc.left - 58.0f - 6.0f, l.cy - 13.0f, l.sec_rc.left - 6.0f, l.cy + 13.0f);
    l.text_left = l.icon_rc.right + 11.0f;
    l.text_right = l.pri_rc.left - 8.0f;
    return l;
}

struct AdhanHeroLayout {
    float pad_x = 20.0f;
    float horizon_y = 0.0f;
    float hcy = 0.0f;
    float div_y = 0.0f;
    float strip_top = 0.0f;
    float strip_bottom = 0.0f;
    D2D1_RECT_F prayed_rc{};
    D2D1_RECT_F snooze_rc{};
    D2D1_RECT_F mute_rc{};
    float text_left = 0.0f;
    float text_right = 0.0f;
};

AdhanHeroLayout compute_adhan_hero_layout(const D2D1_RECT_F& body_rect) {
    AdhanHeroLayout l{};
    l.pad_x = 20.0f;
    l.horizon_y = body_rect.top + 44.0f;
    l.strip_bottom = body_rect.bottom - 11.0f;
    l.strip_top = l.strip_bottom - 27.0f;
    l.div_y = l.strip_top - 6.0f;

    float hero_top = l.horizon_y + 4.0f;
    float hero_bottom = l.div_y - 4.0f;
    l.hcy = (hero_top + hero_bottom) * 0.5f;

    float left = body_rect.left + l.pad_x;
    float right = body_rect.right - l.pad_x;

    // Single compact horizontal action row (32px tall)
    float btn_top = l.hcy - 15.0f;
    float btn_bot = l.hcy + 17.0f;
    l.mute_rc = D2D1::RectF(right - 32.0f, btn_top, right, btn_bot);
    l.snooze_rc = D2D1::RectF(l.mute_rc.left - 78.0f - 6.0f, btn_top, l.mute_rc.left - 6.0f, btn_bot);
    l.prayed_rc = D2D1::RectF(l.snooze_rc.left - 116.0f - 6.0f, btn_top, l.snooze_rc.left - 6.0f, btn_bot);

    l.text_left = left;
    l.text_right = l.prayed_rc.left - 12.0f;
    return l;
}

struct CelestialPalette {
    D2D1_COLOR_F core;
    D2D1_COLOR_F edge;
    D2D1_COLOR_F trail;
    D2D1_COLOR_F glow;
    bool is_moon = false;
};

CelestialPalette celestial_palette_for_prayer(int pidx, bool is_light, float alpha) {
    if (pidx == 4) {
        // Isha: serene silver-blue lunar night
        return {
            is_light ? D2D1::ColorF(0.231f, 0.510f, 0.965f, alpha) : D2D1::ColorF(0.973f, 0.980f, 0.996f, alpha),
            is_light ? D2D1::ColorF(0.118f, 0.251f, 0.686f, alpha) : D2D1::ColorF(0.576f, 0.773f, 0.992f, alpha),
            is_light ? D2D1::ColorF(0.145f, 0.388f, 0.922f, alpha) : D2D1::ColorF(0.576f, 0.773f, 0.992f, alpha),
            is_light ? D2D1::ColorF(0.145f, 0.388f, 0.922f, alpha) : D2D1::ColorF(0.376f, 0.647f, 0.980f, alpha),
            true
        };
    }
    if (pidx == 3) {
        // Maghrib: warm sunset coral-amber
        return {
            is_light ? D2D1::ColorF(0.996f, 0.843f, 0.667f, alpha) : D2D1::ColorF(1.0f, 0.969f, 0.929f, alpha),
            is_light ? D2D1::ColorF(0.761f, 0.255f, 0.047f, alpha) : D2D1::ColorF(0.976f, 0.451f, 0.086f, alpha),
            is_light ? D2D1::ColorF(0.761f, 0.255f, 0.047f, alpha) : D2D1::ColorF(0.984f, 0.573f, 0.235f, alpha),
            is_light ? D2D1::ColorF(0.918f, 0.345f, 0.047f, alpha) : D2D1::ColorF(0.976f, 0.451f, 0.086f, alpha),
            false
        };
    }
    if (pidx == 0) {
        // Fajr: soft dawn gold
        return {
            is_light ? D2D1::ColorF(0.996f, 0.953f, 0.780f, alpha) : D2D1::ColorF(1.0f, 0.984f, 0.922f, alpha),
            is_light ? D2D1::ColorF(0.706f, 0.325f, 0.035f, alpha) : D2D1::ColorF(0.984f, 0.749f, 0.141f, alpha),
            is_light ? D2D1::ColorF(0.706f, 0.325f, 0.035f, alpha) : D2D1::ColorF(0.984f, 0.749f, 0.141f, alpha),
            is_light ? D2D1::ColorF(0.851f, 0.467f, 0.024f, alpha) : D2D1::ColorF(0.961f, 0.620f, 0.043f, alpha),
            false
        };
    }
    // Dhuhr & Asr: radiant burnished amber-gold (4.71:1 light / 9.06:1 dark)
    return {
        is_light ? D2D1::ColorF(0.996f, 0.953f, 0.780f, alpha) : D2D1::ColorF(1.0f, 0.984f, 0.922f, alpha),
        is_light ? D2D1::ColorF(0.706f, 0.325f, 0.035f, alpha) : D2D1::ColorF(0.961f, 0.620f, 0.043f, alpha),
        is_light ? D2D1::ColorF(0.706f, 0.325f, 0.035f, alpha) : D2D1::ColorF(0.984f, 0.749f, 0.141f, alpha),
        is_light ? D2D1::ColorF(0.851f, 0.467f, 0.024f, alpha) : D2D1::ColorF(0.961f, 0.620f, 0.043f, alpha),
        false
    };
}

D2D1_POINT_2F eval_qbezier(D2D1_POINT_2F p0, D2D1_POINT_2F p1, D2D1_POINT_2F p2, float t) {
    float u = 1.0f - t;
    return D2D1::Point2F(
        u * u * p0.x + 2.0f * u * t * p1.x + t * t * p2.x,
        u * u * p0.y + 2.0f * u * t * p1.y + t * t * p2.y
    );
}

D2D1_POINT_2F lerp_pt(D2D1_POINT_2F a, D2D1_POINT_2F b, float t) {
    return D2D1::Point2F(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t);
}

void draw_celestial_body_orb(
    ID2D1DeviceContext* dc,
    ID2D1Factory* factory,
    D2D1_POINT_2F pos,
    float radius,
    float ray_angle_rad,
    const CelestialPalette& pal,
    bool is_light,
    float alpha,
    bool draw_rays
) {
    if (!dc) return;
    // Outer soft corona bloom
    D2D1_COLOR_F g0 = pal.glow; g0.a = (is_light ? 0.24f : 0.38f) * alpha;
    D2D1_COLOR_F g1 = pal.glow; g1.a = (is_light ? 0.08f : 0.14f) * alpha;
    D2D1_COLOR_F g2 = pal.glow; g2.a = 0.0f;
    D2D1_GRADIENT_STOP bstops[3] = { { 0.0f, g0 }, { 0.48f, g1 }, { 1.0f, g2 } };
    winrt::com_ptr<ID2D1GradientStopCollection> bgsc;
    winrt::com_ptr<ID2D1RadialGradientBrush> bgrad;
    float halo_r = radius * 3.1f;
    if (SUCCEEDED(dc->CreateGradientStopCollection(bstops, 3, bgsc.put())) &&
        SUCCEEDED(dc->CreateRadialGradientBrush(
            D2D1::RadialGradientBrushProperties(pos, D2D1::Point2F(0, 0), halo_r, halo_r),
            bgsc.get(), bgrad.put()))) {
        dc->FillEllipse(D2D1::Ellipse(pos, halo_r, halo_r), bgrad.get());
    }

    if (pal.is_moon && factory) {
        // Precision geometric crescent moon (outer disc minus offset cutout)
        winrt::com_ptr<ID2D1EllipseGeometry> outer_g, cut_g;
        winrt::com_ptr<ID2D1PathGeometry> cres_g;
        winrt::com_ptr<ID2D1GeometrySink> sink;
        if (SUCCEEDED(factory->CreateEllipseGeometry(D2D1::Ellipse(pos, radius * 1.08f, radius * 1.08f), outer_g.put())) &&
            SUCCEEDED(factory->CreateEllipseGeometry(
                D2D1::Ellipse(D2D1::Point2F(pos.x + radius * 0.42f, pos.y - radius * 0.30f), radius * 0.90f, radius * 0.90f),
                cut_g.put())) &&
            SUCCEEDED(factory->CreatePathGeometry(cres_g.put())) &&
            SUCCEEDED(cres_g->Open(sink.put())) &&
            SUCCEEDED(outer_g->CombineWithGeometry(cut_g.get(), D2D1_COMBINE_MODE_EXCLUDE, nullptr, sink.get())) &&
            SUCCEEDED(sink->Close())) {
            D2D1_GRADIENT_STOP mstops[2] = { { 0.0f, pal.core }, { 1.0f, pal.edge } };
            winrt::com_ptr<ID2D1GradientStopCollection> mgsc;
            winrt::com_ptr<ID2D1RadialGradientBrush> mgrad;
            if (SUCCEEDED(dc->CreateGradientStopCollection(mstops, 2, mgsc.put())) &&
                SUCCEEDED(dc->CreateRadialGradientBrush(
                    D2D1::RadialGradientBrushProperties(D2D1::Point2F(pos.x - radius * 0.3f, pos.y + radius * 0.2f), D2D1::Point2F(0, 0), radius * 1.4f, radius * 1.4f),
                    mgsc.get(), mgrad.put()))) {
                dc->FillGeometry(cres_g.get(), mgrad.get());
            }
        }
        return;
    }

    // Delicate solar rays rotating subtly as the sun glides
    if (draw_rays && factory) {
        winrt::com_ptr<ID2D1StrokeStyle> rstyle;
        D2D1_STROKE_STYLE_PROPERTIES rprops = D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND);
        factory->CreateStrokeStyle(rprops, nullptr, 0, rstyle.put());
        D2D1_COLOR_F rcol = pal.trail;
        rcol.a = (is_light ? 0.62f : 0.68f) * alpha;
        winrt::com_ptr<ID2D1SolidColorBrush> rbr;
        if (SUCCEEDED(dc->CreateSolidColorBrush(rcol, rbr.put())) && rbr) {
            float r_in = radius + 3.0f;
            float r_out = radius + 6.4f;
            for (int k = 0; k < 8; ++k) {
                float a = ray_angle_rad + static_cast<float>(k) * 0.78539816f;
                float ca = std::cos(a), sa = std::sin(a);
                dc->DrawLine(
                    D2D1::Point2F(pos.x + ca * r_in, pos.y + sa * r_in),
                    D2D1::Point2F(pos.x + ca * r_out, pos.y + sa * r_out),
                    rbr.get(), 1.25f, rstyle.get());
            }
        }
    }

    // Crisp luminous sun sphere (radial gradient from incandescent core to rich amber edge)
    D2D1_GRADIENT_STOP sstops[2] = { { 0.0f, pal.core }, { 1.0f, pal.edge } };
    winrt::com_ptr<ID2D1GradientStopCollection> sgsc;
    winrt::com_ptr<ID2D1RadialGradientBrush> sgrad;
    if (SUCCEEDED(dc->CreateGradientStopCollection(sstops, 2, sgsc.put())) &&
        SUCCEEDED(dc->CreateRadialGradientBrush(
            D2D1::RadialGradientBrushProperties(
                D2D1::Point2F(pos.x - radius * 0.22f, pos.y - radius * 0.22f),
                D2D1::Point2F(0, 0), radius * 1.15f, radius * 1.15f),
            sgsc.get(), sgrad.put()))) {
        dc->FillEllipse(D2D1::Ellipse(pos, radius, radius), sgrad.get());
    }
}

void draw_celestial_sky_orbit(
    ID2D1DeviceContext* dc,
    const D2D1_RECT_F& body_rect,
    float rail_left,
    float rail_right,
    float horizon_y,
    float sun_t,
    int pidx,
    const NotchPrayerState& prayer,
    bool is_light,
    float alpha
) {
    if (!dc) return;
    winrt::com_ptr<ID2D1Factory> factory;
    dc->GetFactory(factory.put());
    if (!factory) return;

    float t = std::clamp(sun_t, 0.02f, 0.98f);
    CelestialPalette pal = celestial_palette_for_prayer(pidx, is_light, alpha);

    D2D1_POINT_2F p0 = D2D1::Point2F(rail_left + 4.0f, horizon_y);
    D2D1_POINT_2F p2 = D2D1::Point2F(rail_right - 4.0f, horizon_y);
    D2D1_POINT_2F p1 = D2D1::Point2F((rail_left + rail_right) * 0.5f, body_rect.top - 10.0f);
    D2D1_POINT_2F sun_pos = eval_qbezier(p0, p1, p2, t);

    // Clip ambient sky glow cleanly inside rounded notch body corners
    winrt::com_ptr<ID2D1RoundedRectangleGeometry> clip_geo;
    winrt::com_ptr<ID2D1Layer> layer;
    bool layer_pushed = false;
    if (SUCCEEDED(factory->CreateRoundedRectangleGeometry(D2D1::RoundedRect(body_rect, 26.0f, 26.0f), clip_geo.put())) &&
        SUCCEEDED(dc->CreateLayer(layer.put()))) {
        dc->PushLayer(D2D1::LayerParameters(body_rect, clip_geo.get()), layer.get());
        layer_pushed = true;
    }

    // Layer 1: Atmospheric sky aura that sweeps across the Notch following the moving sun
    D2D1_COLOR_F a0 = pal.glow; a0.a = (is_light ? 0.16f : 0.22f) * alpha;
    D2D1_COLOR_F a1 = pal.glow; a1.a = (is_light ? 0.05f : 0.06f) * alpha;
    D2D1_COLOR_F a2 = pal.glow; a2.a = 0.0f;
    D2D1_GRADIENT_STOP astops[3] = { { 0.0f, a0 }, { 0.52f, a1 }, { 1.0f, a2 } };
    winrt::com_ptr<ID2D1GradientStopCollection> agsc;
    winrt::com_ptr<ID2D1RadialGradientBrush> agrad;
    if (SUCCEEDED(dc->CreateGradientStopCollection(astops, 3, agsc.put())) &&
        SUCCEEDED(dc->CreateRadialGradientBrush(
            D2D1::RadialGradientBrushProperties(sun_pos, D2D1::Point2F(0, 0), 145.0f, 62.0f),
            agsc.get(), agrad.put()))) {
        dc->FillEllipse(D2D1::Ellipse(sun_pos, 145.0f, 62.0f), agrad.get());
    }

    // Subtle pinpoint star dots for Isha night sky (plain tiny circles only)
    if (pal.is_moon) {
        D2D1_COLOR_F star_col = is_light
            ? D2D1::ColorF(0.145f, 0.388f, 0.922f, 0.30f * alpha)
            : D2D1::ColorF(0.886f, 0.910f, 0.941f, 0.45f * alpha);
        winrt::com_ptr<ID2D1SolidColorBrush> sbr;
        if (SUCCEEDED(dc->CreateSolidColorBrush(star_col, sbr.put())) && sbr) {
            const float sx[4] = { 0.16f, 0.34f, 0.57f, 0.90f };
            const float sy[4] = { 19.0f, 12.0f, 15.0f, 24.0f };
            const float sr[4] = { 1.0f, 1.3f, 0.95f, 1.1f };
            for (int k = 0; k < 4; ++k) {
                float px = rail_left + (rail_right - rail_left) * sx[k];
                dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(px, body_rect.top + sy[k]), sr[k], sr[k]), sbr.get());
            }
        }
    }

    if (layer_pushed) {
        dc->PopLayer();
    }

    // Layer 2: Delicate edge-fading horizon baseline + dawn/dusk endpoint ticks
    D2D1_GRADIENT_STOP hstops[3] = {
        { 0.0f, is_light ? D2D1::ColorF(0.059f, 0.090f, 0.165f, 0.0f) : D2D1::ColorF(1, 1, 1, 0.0f) },
        { 0.5f, is_light ? D2D1::ColorF(0.059f, 0.090f, 0.165f, 0.10f * alpha) : D2D1::ColorF(1, 1, 1, 0.10f * alpha) },
        { 1.0f, is_light ? D2D1::ColorF(0.059f, 0.090f, 0.165f, 0.0f) : D2D1::ColorF(1, 1, 1, 0.0f) }
    };
    winrt::com_ptr<ID2D1GradientStopCollection> hgsc;
    winrt::com_ptr<ID2D1LinearGradientBrush> hgrad;
    if (SUCCEEDED(dc->CreateGradientStopCollection(hstops, 3, hgsc.put())) &&
        SUCCEEDED(dc->CreateLinearGradientBrush(
            D2D1::LinearGradientBrushProperties(D2D1::Point2F(rail_left, horizon_y), D2D1::Point2F(rail_right, horizon_y)),
            hgsc.get(), hgrad.put()))) {
        dc->DrawLine(D2D1::Point2F(rail_left, horizon_y), D2D1::Point2F(rail_right, horizon_y), hgrad.get(), 1.0f);
    }
    winrt::com_ptr<ID2D1SolidColorBrush> tick_br;
    D2D1_COLOR_F tick_col = is_light ? D2D1::ColorF(0.059f, 0.090f, 0.165f, 0.22f * alpha) : D2D1::ColorF(1, 1, 1, 0.22f * alpha);
    if (SUCCEEDED(dc->CreateSolidColorBrush(tick_col, tick_br.put())) && tick_br) {
        dc->FillEllipse(D2D1::Ellipse(p0, 2.0f, 2.0f), tick_br.get());
        dc->FillEllipse(D2D1::Ellipse(p2, 2.0f, 2.0f), tick_br.get());
    }

    // Layer 3: Future curved orbit path ahead of the sun (crisp dashed astronomical arc)
    winrt::com_ptr<ID2D1PathGeometry> rem_geo;
    winrt::com_ptr<ID2D1GeometrySink> rem_sink;
    if (t < 0.99f && SUCCEEDED(factory->CreatePathGeometry(rem_geo.put())) && SUCCEEDED(rem_geo->Open(rem_sink.put()))) {
        D2D1_POINT_2F r1 = lerp_pt(p1, p2, t);
        rem_sink->BeginFigure(sun_pos, D2D1_FIGURE_BEGIN_HOLLOW);
        rem_sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(r1, p2));
        rem_sink->EndFigure(D2D1_FIGURE_END_OPEN);
        if (SUCCEEDED(rem_sink->Close())) {
            const float dashes[2] = { 2.5f, 4.5f };
            winrt::com_ptr<ID2D1StrokeStyle> dash_st;
            D2D1_STROKE_STYLE_PROPERTIES dp = D2D1::StrokeStyleProperties(
                D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND,
                D2D1_LINE_JOIN_ROUND, 10.0f, D2D1_DASH_STYLE_CUSTOM, 0.0f);
            factory->CreateStrokeStyle(dp, dashes, 2, dash_st.put());
            D2D1_COLOR_F rem_col = is_light
                ? D2D1::ColorF(0.059f, 0.090f, 0.165f, 0.18f * alpha)
                : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.17f * alpha);
            winrt::com_ptr<ID2D1SolidColorBrush> rem_br;
            if (SUCCEEDED(dc->CreateSolidColorBrush(rem_col, rem_br.put())) && rem_br) {
                dc->DrawGeometry(rem_geo.get(), rem_br.get(), 1.25f, dash_st.get());
            }
        }
    }

    // Layer 4: Illuminated traversed curved orbit trail [0 .. t] via exact De Casteljau split
    winrt::com_ptr<ID2D1PathGeometry> tr_geo;
    winrt::com_ptr<ID2D1GeometrySink> tr_sink;
    if (t > 0.01f && SUCCEEDED(factory->CreatePathGeometry(tr_geo.put())) && SUCCEEDED(tr_geo->Open(tr_sink.put()))) {
        D2D1_POINT_2F q1 = lerp_pt(p0, p1, t);
        tr_sink->BeginFigure(p0, D2D1_FIGURE_BEGIN_HOLLOW);
        tr_sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(q1, sun_pos));
        tr_sink->EndFigure(D2D1_FIGURE_END_OPEN);
        if (SUCCEEDED(tr_sink->Close())) {
            winrt::com_ptr<ID2D1StrokeStyle> round_st;
            D2D1_STROKE_STYLE_PROPERTIES rp = D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND);
            factory->CreateStrokeStyle(rp, nullptr, 0, round_st.put());

            // Soft wide glow trail
            D2D1_COLOR_F tg0 = pal.trail; tg0.a = 0.0f;
            D2D1_COLOR_F tg1 = pal.trail; tg1.a = (is_light ? 0.18f : 0.28f) * alpha;
            D2D1_GRADIENT_STOP tgstops[2] = { { 0.0f, tg0 }, { 1.0f, tg1 } };
            winrt::com_ptr<ID2D1GradientStopCollection> tggsc;
            winrt::com_ptr<ID2D1LinearGradientBrush> tggrad;
            if (SUCCEEDED(dc->CreateGradientStopCollection(tgstops, 2, tggsc.put())) &&
                SUCCEEDED(dc->CreateLinearGradientBrush(
                    D2D1::LinearGradientBrushProperties(p0, sun_pos), tggsc.get(), tggrad.put()))) {
                dc->DrawGeometry(tr_geo.get(), tggrad.get(), 5.5f, round_st.get());
            }

            // Razor-sharp luminous core arc
            D2D1_COLOR_F tc0 = pal.trail; tc0.a = 0.08f * alpha;
            D2D1_COLOR_F tc1 = pal.trail; tc1.a = 0.96f * alpha;
            D2D1_GRADIENT_STOP tcstops[2] = { { 0.0f, tc0 }, { 1.0f, tc1 } };
            winrt::com_ptr<ID2D1GradientStopCollection> tcgsc;
            winrt::com_ptr<ID2D1LinearGradientBrush> tcgrad;
            if (SUCCEEDED(dc->CreateGradientStopCollection(tcstops, 2, tcgsc.put())) &&
                SUCCEEDED(dc->CreateLinearGradientBrush(
                    D2D1::LinearGradientBrushProperties(p0, sun_pos), tcgsc.get(), tcgrad.put()))) {
                dc->DrawGeometry(tr_geo.get(), tcgrad.get(), 2.0f, round_st.get());
            }
        }
    }

    // Subtle orbital waypoint markers for the 5 prayers along the curve
    static constexpr float kNodeT[5] = { 0.14f, 0.34f, 0.50f, 0.72f, 0.86f };
    for (int i = 0; i < 5; ++i) {
        if (std::abs(kNodeT[i] - t) < 0.055f) continue; // Keep space crisp around the sun itself
        D2D1_POINT_2F np = eval_qbezier(p0, p1, p2, kNodeT[i]);
        bool passed = (kNodeT[i] < t) || prayer.completed[static_cast<size_t>(i)];
        D2D1_COLOR_F ncol = passed
            ? D2D1::ColorF(pal.trail.r, pal.trail.g, pal.trail.b, 0.72f * alpha)
            : (is_light ? D2D1::ColorF(0.059f, 0.090f, 0.165f, 0.24f * alpha) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.24f * alpha));
        winrt::com_ptr<ID2D1SolidColorBrush> nbr;
        if (SUCCEEDED(dc->CreateSolidColorBrush(ncol, nbr.put())) && nbr) {
            dc->FillEllipse(D2D1::Ellipse(np, passed ? 2.4f : 1.9f, passed ? 2.4f : 1.9f), nbr.get());
        }
    }

    // Layer 5: Luminous sun (or crescent moon for Isha) gliding along the curve
    draw_celestial_body_orb(dc, factory.get(), sun_pos, 6.2f, t * 1.6f, pal, is_light, alpha, true);
}

void draw_notch_prayer_toast(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& body_rect,
    const NotchPrayerToastState& toast,
    const NotchPrayerState& prayer,
    const NotchIdleOverlayInteraction& inter,
    bool is_light,
    float alpha
) {
    if (!dc || !dwrite || !toast.active || alpha <= 0.02f) return;
    static const char* kNamesId[5] = { "Subuh", "Dzuhur", "Ashar", "Maghrib", "Isya" };
    static const char* kNamesEn[5] = { "Fajr", "Dhuhr", "Asr", "Maghrib", "Isha" };
    const char* const* kNames = is_id_ui() ? kNamesId : kNamesEn;
    static const int kRakat[5] = { 2, 4, 4, 3, 4 };
    static constexpr float kPrayerOrbitDefaults[5] = { 0.24f, 0.50f, 0.72f, 0.86f, 0.76f };
    auto fmt_hm = [](int mins) -> std::string {
        int m = std::clamp(mins, 0, 1439);
        char b[8]{};
        std::snprintf(b, sizeof(b), "%02d:%02d", m / 60, m % 60);
        return b;
    };
    int pidx = std::clamp(toast.prayer_index, 0, 4);
    const std::string p_name = kNames[pidx];
    const std::string p_time = fmt_hm(prayer.prayer_mins[static_cast<size_t>(pidx)]);

    // Verified WCAG AA semantic tokens (dark & light)
    D2D1_COLOR_F accent = is_light
        ? D2D1::ColorF(0.016f, 0.471f, 0.341f, alpha)   // #047857 (5.14:1 on light)
        : D2D1::ColorF(0.290f, 0.871f, 0.502f, alpha);  // #4ADE80 (11.17:1 on dark)
    D2D1_COLOR_F ink_pri = is_light
        ? D2D1::ColorF(0.059f, 0.090f, 0.165f, alpha)   // #0F172A
        : D2D1::ColorF(0.973f, 0.980f, 0.988f, alpha);  // #F8FAFC
    D2D1_COLOR_F ink_sec = is_light
        ? D2D1::ColorF(0.200f, 0.255f, 0.333f, alpha)   // #334155
        : D2D1::ColorF(0.796f, 0.835f, 0.882f, alpha);  // #CBD5E1
    D2D1_COLOR_F ink_muted = is_light
        ? D2D1::ColorF(0.278f, 0.333f, 0.412f, alpha)   // #475569
        : D2D1::ColorF(0.580f, 0.639f, 0.722f, alpha);  // #94A3B8

    // 1) PRE-REMINDER (448x68) with matching mini curved celestial orbit emblem
    if (!toast.is_prayer_time) {
        auto l = compute_prayer_pre_layout(body_rect);
        CelestialPalette cpal = celestial_palette_for_prayer(pidx, is_light, alpha);

        // Squircle sky badge (radius 11px) with miniature curved orbit + sun/moon dot
        D2D1_GRADIENT_STOP estops[2] = {
            { 0.0f, D2D1::ColorF(cpal.glow.r, cpal.glow.g, cpal.glow.b, (is_light ? 0.13f : 0.15f) * alpha) },
            { 1.0f, D2D1::ColorF(cpal.glow.r, cpal.glow.g, cpal.glow.b, 0.04f * alpha) }
        };
        winrt::com_ptr<ID2D1GradientStopCollection> egsc;
        winrt::com_ptr<ID2D1LinearGradientBrush> egrad;
        if (SUCCEEDED(dc->CreateGradientStopCollection(estops, 2, egsc.put())) &&
            SUCCEEDED(dc->CreateLinearGradientBrush(
                D2D1::LinearGradientBrushProperties(D2D1::Point2F(l.icon_rc.left, l.icon_rc.top), D2D1::Point2F(l.icon_rc.left, l.icon_rc.bottom)),
                egsc.get(), egrad.put()))) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(l.icon_rc, 11.0f, 11.0f), egrad.get());
        }
        winrt::com_ptr<ID2D1SolidColorBrush> ibrd;
        D2D1_COLOR_F ebrd_col = D2D1::ColorF(cpal.trail.r, cpal.trail.g, cpal.trail.b, 0.28f * alpha);
        if (SUCCEEDED(dc->CreateSolidColorBrush(ebrd_col, ibrd.put())) && ibrd) {
            dc->DrawRoundedRectangle(D2D1::RoundedRect(l.icon_rc, 11.0f, 11.0f), ibrd.get(), 1.0f);
        }

        // Miniature curved orbit arc + luminous orb inside squircle
        winrt::com_ptr<ID2D1Factory> factory;
        dc->GetFactory(factory.put());
        if (factory) {
            D2D1_POINT_2F mp0 = D2D1::Point2F(l.icon_rc.left + 6.0f, l.icon_rc.bottom - 10.0f);
            D2D1_POINT_2F mp2 = D2D1::Point2F(l.icon_rc.right - 6.0f, l.icon_rc.bottom - 10.0f);
            D2D1_POINT_2F mp1 = D2D1::Point2F((l.icon_rc.left + l.icon_rc.right) * 0.5f, l.icon_rc.top + 1.0f);
            float mt = kPrayerOrbitDefaults[pidx];
            D2D1_POINT_2F mpos = eval_qbezier(mp0, mp1, mp2, mt);
            winrt::com_ptr<ID2D1PathGeometry> mgeo;
            winrt::com_ptr<ID2D1GeometrySink> msink;
            if (SUCCEEDED(factory->CreatePathGeometry(mgeo.put())) && SUCCEEDED(mgeo->Open(msink.put()))) {
                msink->BeginFigure(mp0, D2D1_FIGURE_BEGIN_HOLLOW);
                msink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(mp1, mp2));
                msink->EndFigure(D2D1_FIGURE_END_OPEN);
                if (SUCCEEDED(msink->Close())) {
                    winrt::com_ptr<ID2D1SolidColorBrush> abr;
                    D2D1_COLOR_F acol = D2D1::ColorF(cpal.trail.r, cpal.trail.g, cpal.trail.b, 0.52f * alpha);
                    if (SUCCEEDED(dc->CreateSolidColorBrush(acol, abr.put())) && abr) {
                        dc->DrawGeometry(mgeo.get(), abr.get(), 1.25f);
                    }
                }
            }
            draw_celestial_body_orb(dc, factory.get(), mpos, 3.6f, 0.0f, cpal, is_light, alpha, false);
        }

        // Monochrome high-contrast primary + calm ghost close button (radius 10px)
        bool pri_hov = (inter.hovered == NotchIdleOverlayHitZone::PrayerPrimaryBtn);
        bool sec_hov = (inter.hovered == NotchIdleOverlayHitZone::PrayerSecondaryBtn);
        D2D1_COLOR_F pri_bg = is_light
            ? (pri_hov ? D2D1::ColorF(0.118f, 0.161f, 0.231f, alpha) : D2D1::ColorF(0.059f, 0.090f, 0.165f, alpha))
            : (pri_hov ? D2D1::ColorF(1.0f, 1.0f, 1.0f, alpha) : D2D1::ColorF(0.953f, 0.965f, 0.980f, alpha));
        D2D1_COLOR_F pri_fg = is_light ? D2D1::ColorF(0.973f, 0.980f, 0.988f, alpha) : D2D1::ColorF(0.035f, 0.035f, 0.043f, alpha);
        D2D1_COLOR_F sec_bg = is_light
            ? D2D1::ColorF(0.059f, 0.090f, 0.165f, (sec_hov ? 0.10f : 0.05f) * alpha)
            : D2D1::ColorF(1.0f, 1.0f, 1.0f, (sec_hov ? 0.11f : 0.06f) * alpha);
        D2D1_COLOR_F sec_brd = is_light
            ? D2D1::ColorF(0.059f, 0.090f, 0.165f, (sec_hov ? 0.20f : 0.12f) * alpha)
            : D2D1::ColorF(1.0f, 1.0f, 1.0f, (sec_hov ? 0.18f : 0.10f) * alpha);

        draw_pill_btn(dc, dwrite, l.pri_rc, trw(L"Jadwal", L"Times"),
            pri_bg, D2D1::ColorF(0, 0, 0, 0), pri_fg,
            8.0f, 10.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, false);
        draw_pill_btn(dc, dwrite, l.sec_rc, trw(L"Tutup", L"Close"),
            sec_bg, sec_brd, ink_pri,
            8.0f, 10.5f, DWRITE_FONT_WEIGHT_MEDIUM, false);

        // Two-line calm editorial stack
        char status_buf[96]{};
        std::snprintf(status_buf, sizeof(status_buf), tr("%d mnt menuju %s · %s", "%d min to %s · %s"),
            std::max(1, toast.minutes_left), p_name.c_str(), toast.location_name.c_str());
        draw_notch_text(dc, dwrite, utf8_to_wide_toast(status_buf), L"Segoe UI", 10.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(l.text_left, l.cy - 16.0f, l.text_right, l.cy - 1.0f), accent, DWRITE_TEXT_ALIGNMENT_LEADING);

        char detail_buf[96]{};
        std::snprintf(detail_buf, sizeof(detail_buf), tr("Pukul %s · %d Rakaat", "At %s · %d Rakat"),
            p_time.c_str(), kRakat[pidx]);
        draw_notch_text(dc, dwrite, utf8_to_wide_toast(detail_buf), L"Segoe UI", 12.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(l.text_left, l.cy + 0.0f, l.text_right, l.cy + 17.0f), ink_pri, DWRITE_TEXT_ALIGNMENT_LEADING);
        return;
    }

    // 2) ADZAN NOW COMPACT CELESTIAL SUN-ORBIT ALERT (548x152)
    auto l = compute_adhan_hero_layout(body_rect);
    float rail_left = body_rect.left + l.pad_x;
    float rail_right = body_rect.right - l.pad_x;
    float sun_t = (toast.orbit_t > 0.001f) ? toast.orbit_t : kPrayerOrbitDefaults[pidx];

    // Upper celestial curved orbit sky canopy with gliding luminous sun/moon
    draw_celestial_sky_orbit(dc, body_rect, rail_left, rail_right, l.horizon_y, sun_t, pidx, prayer, is_light, alpha);

    // Left compact editorial identity (status row + inline Name & Time/City)
    winrt::com_ptr<ID2D1SolidColorBrush> dot_br;
    if (SUCCEEDED(dc->CreateSolidColorBrush(accent, dot_br.put())) && dot_br) {
        dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(l.text_left + 2.5f, l.hcy - 14.5f), 2.5f, 2.5f), dot_br.get());
    }
    char status_line[64]{};
    std::snprintf(status_line, sizeof(status_line), tr("Adzan Sekarang · %d Rakaat", "Adhan Now · %d Rakat"), kRakat[pidx]);
    draw_notch_text(dc, dwrite, utf8_to_wide_toast(status_line), L"Segoe UI", 10.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
        D2D1::RectF(l.text_left + 10.0f, l.hcy - 22.0f, l.text_right, l.hcy - 7.0f), accent, DWRITE_TEXT_ALIGNMENT_LEADING);

    std::wstring pname_w = utf8_to_wide_toast(p_name);
    float pname_w_px = measure_toast_text_width(dwrite, pname_w, 25.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD);
    draw_notch_text(dc, dwrite, pname_w, L"Segoe UI", 25.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
        D2D1::RectF(l.text_left, l.hcy - 6.0f, l.text_right, l.hcy + 23.0f), ink_pri, DWRITE_TEXT_ALIGNMENT_LEADING);

    float meta_x = l.text_left + pname_w_px + 10.0f;
    if (meta_x + 48.0f < l.text_right) {
        std::string meta_txt = p_time + " · " + toast.location_name;
        draw_notch_text(dc, dwrite, utf8_to_wide_toast(meta_txt), L"Segoe UI", 12.5f, DWRITE_FONT_WEIGHT_MEDIUM,
            D2D1::RectF(meta_x, l.hcy + 2.0f, l.text_right, l.hcy + 21.0f), ink_sec, DWRITE_TEXT_ALIGNMENT_LEADING);
    }

    // Right inline tactile action row (Primary CTA + Remind 5m + Mute)
    bool pri_hov = (inter.hovered == NotchIdleOverlayHitZone::PrayerPrimaryBtn);
    bool sec_hov = (inter.hovered == NotchIdleOverlayHitZone::PrayerSecondaryBtn);
    bool mute_hov = (inter.hovered == NotchIdleOverlayHitZone::PrayerMuteBtn);

    D2D1_COLOR_F pri_bg = is_light
        ? (pri_hov ? D2D1::ColorF(0.118f, 0.161f, 0.231f, alpha) : D2D1::ColorF(0.059f, 0.090f, 0.165f, alpha))
        : (pri_hov ? D2D1::ColorF(1.0f, 1.0f, 1.0f, alpha) : D2D1::ColorF(0.961f, 0.973f, 0.984f, alpha));
    D2D1_COLOR_F pri_fg = is_light
        ? D2D1::ColorF(0.973f, 0.980f, 0.988f, alpha)
        : D2D1::ColorF(0.035f, 0.035f, 0.043f, alpha);
    D2D1_COLOR_F pri_chk = is_light
        ? D2D1::ColorF(0.290f, 0.871f, 0.502f, alpha)   // #4ADE80 on #0F172A (10.25:1)
        : D2D1::ColorF(0.082f, 0.502f, 0.239f, alpha);  // #15803D on #F8FAFC (4.79:1)

    winrt::com_ptr<ID2D1SolidColorBrush> pbg_br;
    if (SUCCEEDED(dc->CreateSolidColorBrush(pri_bg, pbg_br.put())) && pbg_br) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(l.prayed_rc, 10.0f, 10.0f), pbg_br.get());
    }
    const std::wstring prayed_lbl = trw(L"Sudah sholat", L"I've prayed");
    float lbl_w = measure_toast_text_width(dwrite, prayed_lbl, 11.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD);
    float icon_w = 12.0f;
    float icon_gap = 5.5f;
    float group_w = icon_w + icon_gap + lbl_w;
    float group_x = (l.prayed_rc.left + l.prayed_rc.right - group_w) * 0.5f;
    float pri_cy = (l.prayed_rc.top + l.prayed_rc.bottom) * 0.5f;
    draw_lucide_icon(dc, LucideIcon::Check, group_x + icon_w * 0.5f, pri_cy, icon_w, pri_chk, 2.5f);
    draw_notch_text(dc, dwrite, prayed_lbl, L"Segoe UI", 11.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
        D2D1::RectF(group_x + icon_w + icon_gap, l.prayed_rc.top, l.prayed_rc.right - 4.0f, l.prayed_rc.bottom),
        pri_fg, DWRITE_TEXT_ALIGNMENT_LEADING);

    D2D1_COLOR_F sec_bg = is_light
        ? D2D1::ColorF(0.059f, 0.090f, 0.165f, (sec_hov ? 0.10f : 0.05f) * alpha)
        : D2D1::ColorF(1.0f, 1.0f, 1.0f, (sec_hov ? 0.11f : 0.06f) * alpha);
    D2D1_COLOR_F sec_brd = is_light
        ? D2D1::ColorF(0.059f, 0.090f, 0.165f, (sec_hov ? 0.20f : 0.11f) * alpha)
        : D2D1::ColorF(1.0f, 1.0f, 1.0f, (sec_hov ? 0.18f : 0.10f) * alpha);
    draw_pill_btn(dc, dwrite, l.snooze_rc, trw(L"Ingat 5m", L"Remind 5m"),
        sec_bg, sec_brd, ink_pri,
        10.0f, 11.0f, DWRITE_FONT_WEIGHT_MEDIUM, false);

    D2D1_COLOR_F m_bg = is_light
        ? D2D1::ColorF(0.059f, 0.090f, 0.165f, (mute_hov ? 0.10f : 0.05f) * alpha)
        : D2D1::ColorF(1.0f, 1.0f, 1.0f, (mute_hov ? 0.11f : 0.06f) * alpha);
    D2D1_COLOR_F m_brd = is_light
        ? D2D1::ColorF(0.059f, 0.090f, 0.165f, (mute_hov ? 0.20f : 0.11f) * alpha)
        : D2D1::ColorF(1.0f, 1.0f, 1.0f, (mute_hov ? 0.18f : 0.10f) * alpha);
    draw_pill_btn(dc, dwrite, l.mute_rc, L"", m_bg, m_brd, ink_pri, 10.0f, 11.0f, DWRITE_FONT_WEIGHT_MEDIUM, false);
    draw_lucide_icon(dc, LucideIcon::BellOff,
        (l.mute_rc.left + l.mute_rc.right) * 0.5f,
        (l.mute_rc.top + l.mute_rc.bottom) * 0.5f,
        13.5f, ink_sec, 1.9f);

    // Subtle fading horizontal hairline divider above compact schedule strip
    D2D1_GRADIENT_STOP dstops[3] = {
        { 0.0f, is_light ? D2D1::ColorF(0.059f, 0.090f, 0.165f, 0.0f) : D2D1::ColorF(1, 1, 1, 0.0f) },
        { 0.5f, is_light ? D2D1::ColorF(0.059f, 0.090f, 0.165f, 0.12f * alpha) : D2D1::ColorF(1, 1, 1, 0.12f * alpha) },
        { 1.0f, is_light ? D2D1::ColorF(0.059f, 0.090f, 0.165f, 0.0f) : D2D1::ColorF(1, 1, 1, 0.0f) }
    };
    winrt::com_ptr<ID2D1GradientStopCollection> dgsc;
    winrt::com_ptr<ID2D1LinearGradientBrush> dgrad;
    if (SUCCEEDED(dc->CreateGradientStopCollection(dstops, 3, dgsc.put())) &&
        SUCCEEDED(dc->CreateLinearGradientBrush(
            D2D1::LinearGradientBrushProperties(D2D1::Point2F(rail_left, l.div_y), D2D1::Point2F(rail_right, l.div_y)),
            dgsc.get(), dgrad.put()))) {
        dc->DrawLine(D2D1::Point2F(rail_left, l.div_y), D2D1::Point2F(rail_right, l.div_y), dgrad.get(), 1.0f);
    }

    // Bottom compact single-line 5-prayer inline strip (27px tall)
    bool strip_hov = (inter.hovered == NotchIdleOverlayHitZone::PrayerStripTab);
    float col_gap = 4.0f;
    float col_w = ((rail_right - rail_left) - col_gap * 4.0f) / 5.0f;
    for (int i = 0; i < 5; ++i) {
        D2D1_RECT_F crc = D2D1::RectF(rail_left + i * (col_w + col_gap), l.strip_top, rail_left + i * (col_w + col_gap) + col_w, l.strip_bottom);
        bool cur = (i == pidx);
        bool done = prayer.completed[static_cast<size_t>(i)];

        if (cur) {
            D2D1_COLOR_F cbg = is_light
                ? D2D1::ColorF(0.059f, 0.090f, 0.165f, (strip_hov ? 0.08f : 0.055f) * alpha)
                : D2D1::ColorF(1.0f, 1.0f, 1.0f, (strip_hov ? 0.09f : 0.065f) * alpha);
            D2D1_COLOR_F cbrd = is_light
                ? D2D1::ColorF(0.016f, 0.471f, 0.341f, 0.24f * alpha)
                : D2D1::ColorF(0.290f, 0.871f, 0.502f, 0.22f * alpha);
            winrt::com_ptr<ID2D1SolidColorBrush> cbg_br, cbrd_br, ind_br;
            if (SUCCEEDED(dc->CreateSolidColorBrush(cbg, cbg_br.put())) && cbg_br) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(crc, 8.0f, 8.0f), cbg_br.get());
            }
            if (SUCCEEDED(dc->CreateSolidColorBrush(cbrd, cbrd_br.put())) && cbrd_br) {
                dc->DrawRoundedRectangle(D2D1::RoundedRect(crc, 8.0f, 8.0f), cbrd_br.get(), 1.0f);
            }
            float icx = (crc.left + crc.right) * 0.5f;
            if (SUCCEEDED(dc->CreateSolidColorBrush(accent, ind_br.put())) && ind_br) {
                dc->FillRoundedRectangle(
                    D2D1::RoundedRect(D2D1::RectF(icx - 7.0f, crc.top + 0.5f, icx + 7.0f, crc.top + 2.5f), 1.0f, 1.0f),
                    ind_br.get());
            }
        } else if (strip_hov) {
            D2D1_COLOR_F hbg = is_light
                ? D2D1::ColorF(0.059f, 0.090f, 0.165f, 0.03f * alpha)
                : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.03f * alpha);
            winrt::com_ptr<ID2D1SolidColorBrush> hbg_br;
            if (SUCCEEDED(dc->CreateSolidColorBrush(hbg, hbg_br.put())) && hbg_br) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(crc, 8.0f, 8.0f), hbg_br.get());
            }
        }

        // Single-line inline [check] Name Time centered cleanly in column
        std::wstring name_w = utf8_to_wide_toast(kNames[i]);
        std::wstring time_w = utf8_to_wide_toast(fmt_hm(prayer.prayer_mins[static_cast<size_t>(i)]));
        DWRITE_FONT_WEIGHT nw_wt = cur ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_MEDIUM;
        DWRITE_FONT_WEIGHT tw_wt = cur ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_NORMAL;
        float nw = measure_toast_text_width(dwrite, name_w, 10.5f, nw_wt);
        float tw = measure_toast_text_width(dwrite, time_w, 10.5f, tw_wt);
        float chk_w = (done && !cur) ? 10.5f : 0.0f;
        float mid_gap = 4.5f;
        float total_w = chk_w + nw + mid_gap + tw;
        float gx = (crc.left + crc.right - total_w) * 0.5f;
        float cy_row = (crc.top + crc.bottom) * 0.5f + (cur ? 0.5f : 0.0f);

        if (done && !cur) {
            draw_lucide_icon(dc, LucideIcon::Check, gx + 3.75f, cy_row, 7.5f, accent, 2.3f);
            gx += chk_w;
        }
        draw_notch_text(dc, dwrite, name_w, L"Segoe UI", 10.5f, nw_wt,
            D2D1::RectF(gx, crc.top + (cur ? 1.0f : 0.0f), crc.right - 2.0f, crc.bottom),
            cur ? accent : ink_muted, DWRITE_TEXT_ALIGNMENT_LEADING);
        draw_notch_text(dc, dwrite, time_w, L"Segoe UI", 10.5f, tw_wt,
            D2D1::RectF(gx + nw + mid_gap, crc.top + (cur ? 1.0f : 0.0f), crc.right - 2.0f, crc.bottom),
            cur ? ink_pri : ink_sec, DWRITE_TEXT_ALIGNMENT_LEADING);
    }
}

NotchIdleOverlayHitResult hit_test_notch_idle_overlay(
    NotchIdleMode mode,
    const D2D1_RECT_F& body_rect,
    const NotchWaterToastState& water_toast,
    const NotchPrayerToastState& prayer_toast,
    float x_dip,
    float y_dip,
    const NotchIdleNotifState* notif
) {
    NotchIdleOverlayHitResult res{};
    if (!pt_in_toast_rc(body_rect, x_dip, y_dip)) return res;
    res.zone = NotchIdleOverlayHitZone::Body;

    float cy = (body_rect.top + body_rect.bottom) * 0.5f;
    float pad_x = 14.0f;

    if (mode == NotchIdleMode::NotifBanner && notif && notif->has_banner_dismiss()) {
        float b_reserve = (notif->expires_at_ms > notif->created_ms && notif->duration_ms > 0) ? 2.5f : 0.0f;
        float bcy = (body_rect.top + (body_rect.bottom - b_reserve)) * 0.5f;
        const float btn_sz = 24.0f;
        const float btn_r = btn_sz * 0.5f;
        D2D1_RECT_F dis_rc = D2D1::RectF(
            body_rect.right - 12.0f - btn_sz,
            bcy - btn_r,
            body_rect.right - 12.0f,
            bcy + btn_r
        );
        if (pt_in_toast_rc(dis_rc, x_dip, y_dip)) {
            res.zone = NotchIdleOverlayHitZone::NotifDismissBtn;
            return res;
        }
        if (notif->has_banner_open_app()) {
            D2D1_RECT_F open_rc = D2D1::RectF(
                dis_rc.left - 6.0f - btn_sz,
                bcy - btn_r,
                dis_rc.left - 6.0f,
                bcy + btn_r
            );
            if (pt_in_toast_rc(open_rc, x_dip, y_dip)) {
                res.zone = NotchIdleOverlayHitZone::NotifOpenAppBtn;
                return res;
            }
        }
        return res;
    }

    if (mode == NotchIdleMode::MediaIdle || mode == NotchIdleMode::LyricsIdle) {
        D2D1_RECT_F viz_rc = D2D1::RectF(body_rect.right - 38.0f, body_rect.top, body_rect.right, body_rect.bottom);
        if (pt_in_toast_rc(viz_rc, x_dip, y_dip)) {
            res.zone = NotchIdleOverlayHitZone::MediaVisualizerToggle;
        }
        return res;
    }

    if (mode == NotchIdleMode::PomoCompleteAlert) {
        D2D1_RECT_F accept_rc = D2D1::RectF(body_rect.right - 122.0f, cy - 18.0f, body_rect.right - 18.0f, cy + 18.0f);
        D2D1_RECT_F skip_rc = D2D1::RectF(accept_rc.left - 66.0f, cy - 18.0f, accept_rc.left - 8.0f, cy + 18.0f);
        if (pt_in_toast_rc(accept_rc, x_dip, y_dip)) res.zone = NotchIdleOverlayHitZone::PomoAlertAcceptBtn;
        else if (pt_in_toast_rc(skip_rc, x_dip, y_dip)) res.zone = NotchIdleOverlayHitZone::PomoAlertSkipBtn;
        return res;
    }

    if (mode == NotchIdleMode::WaterToast) {
        if (water_toast.kind == NotchWaterToastKind::TimeToDrink) {
            D2D1_RECT_F sec_rc = D2D1::RectF(body_rect.right - 78.0f, cy - 14.0f, body_rect.right - pad_x, cy + 14.0f);
            D2D1_RECT_F pri_rc = D2D1::RectF(sec_rc.left - 74.0f, cy - 14.0f, sec_rc.left - 6.0f, cy + 14.0f);
            if (pt_in_toast_rc(pri_rc, x_dip, y_dip)) res.zone = NotchIdleOverlayHitZone::WaterPrimaryBtn;
            else if (pt_in_toast_rc(sec_rc, x_dip, y_dip)) res.zone = NotchIdleOverlayHitZone::WaterSecondaryBtn;
        } else if (water_toast.kind == NotchWaterToastKind::Logged) {
            D2D1_RECT_F undo_rc = D2D1::RectF(body_rect.right - 68.0f, cy - 12.0f, body_rect.right - pad_x, cy + 12.0f);
            if (pt_in_toast_rc(undo_rc, x_dip, y_dip)) res.zone = NotchIdleOverlayHitZone::WaterSecondaryBtn;
        } else if (water_toast.kind == NotchWaterToastKind::StreakThreatened) {
            D2D1_RECT_F sec_rc = D2D1::RectF(body_rect.right - 74.0f, cy - 14.0f, body_rect.right - pad_x, cy + 14.0f);
            D2D1_RECT_F pri_rc = D2D1::RectF(sec_rc.left - 78.0f, cy - 14.0f, sec_rc.left - 6.0f, cy + 14.0f);
            if (pt_in_toast_rc(pri_rc, x_dip, y_dip)) res.zone = NotchIdleOverlayHitZone::WaterPrimaryBtn;
            else if (pt_in_toast_rc(sec_rc, x_dip, y_dip)) res.zone = NotchIdleOverlayHitZone::WaterSecondaryBtn;
        } else if (water_toast.kind == NotchWaterToastKind::StreakIncreased) {
            D2D1_RECT_F view_rc = D2D1::RectF(body_rect.right - 66.0f, cy - 13.0f, body_rect.right - pad_x, cy + 13.0f);
            if (pt_in_toast_rc(view_rc, x_dip, y_dip)) res.zone = NotchIdleOverlayHitZone::WaterPrimaryBtn;
        }
        return res;
    }

    if (mode == NotchIdleMode::PrayerToast) {
        if (!prayer_toast.is_prayer_time) {
            auto l = compute_prayer_pre_layout(body_rect);
            if (pt_in_toast_rc(l.pri_rc, x_dip, y_dip)) res.zone = NotchIdleOverlayHitZone::PrayerPrimaryBtn;
            else if (pt_in_toast_rc(l.sec_rc, x_dip, y_dip)) res.zone = NotchIdleOverlayHitZone::PrayerSecondaryBtn;
        } else {
            auto l = compute_adhan_hero_layout(body_rect);
            if (pt_in_toast_rc(l.prayed_rc, x_dip, y_dip)) res.zone = NotchIdleOverlayHitZone::PrayerPrimaryBtn;
            else if (pt_in_toast_rc(l.snooze_rc, x_dip, y_dip)) res.zone = NotchIdleOverlayHitZone::PrayerSecondaryBtn;
            else if (pt_in_toast_rc(l.mute_rc, x_dip, y_dip)) res.zone = NotchIdleOverlayHitZone::PrayerMuteBtn;
            else if (y_dip >= l.strip_top - 4.0f) res.zone = NotchIdleOverlayHitZone::PrayerStripTab;
        }
    }
    return res;
}

} // namespace gili
