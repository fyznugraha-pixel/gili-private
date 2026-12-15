#pragma once

#include <d2d1_3.h>
#include <string>

namespace gili {

// Draws an authentic app logo inside `box_rect` (1:1 port of NotifIcon.tsx + MixerAppIcon.tsx + appLogoResolver.ts).
// Loads cached PNG/WebP bitmaps from public/logo/ and public/gili-icons/ via WIC, with crisp Direct2D brand vector
// logos for SVG-only brands (WhatsApp, Telegram, Discord fallback) and Lucide glyphs for Reminders/System Sounds.
void draw_notch_app_logo_box(
    ID2D1DeviceContext* dc,
    const D2D1_RECT_F& box_rect,
    float corner_radius,
    const std::string& app_name,
    const std::string& category_hint,
    bool muted,
    float alpha,
    bool use_tinted_notif_box = true,
    const std::string& aumid = ""
);

// Releases cached device-dependent logo bitmaps and SVG documents prior to D2D device teardown/recreation.
void notch_clear_app_logo_cache();
void notch_clear_app_logo_cache_for_dc(ID2D1DeviceContext* dc);

} // namespace gili
