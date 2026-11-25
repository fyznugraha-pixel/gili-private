use crate::assets::{draw_rounded_image, qris_support_bitmap, saweria_logo_bitmap, sociabuzz_logo_bitmap, DecodedImage};
use crate::controls::{paint_card, text_style, SettingsPalette};
use crate::icons::{draw_ui_icon, UiIcon};
use crate::model::{HitAction, Language, SettingsHitMap, SettingsWindowState};
use gili_core::color::RgbaColor;
use gili_native_gfx::canvas::GfxCanvas;
use gili_native_gfx::geometry::{RectF, VAlign};

#[allow(clippy::too_many_arguments)]
fn paint_donation_link_card(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    w: f32,
    logo: Option<&DecodedImage>,
    title: &str,
    url: &str,
    open_label: &str,
    open_bg: RgbaColor,
    copy_act: &'static str,
    open_act: &'static str,
    copied: bool,
    is_id: bool,
    pal: &SettingsPalette,
    hits: &mut SettingsHitMap,
) -> f32 {
    let open_w = canvas.measure_text(open_label, text_style(12.0, 600, RgbaColor::WHITE), 180.0).width.ceil() + 42.0;
    let copy_lbl = if copied {
        if is_id { "Tersalin" } else { "Copied" }
    } else if is_id {
        "Salin Link"
    } else {
        "Copy Link"
    };
    let copy_w = canvas.measure_text(copy_lbl, text_style(11.5, 500, pal.text_primary), 140.0).width.ceil() + 38.0;
    let url_w = canvas.measure_text(url, text_style(11.5, 400, pal.text_primary), 420.0).width.ceil();
    let wraps = url.len() > 26 || 52.0 + url_w + 18.0 + copy_w + 8.0 + open_w > (w - 32.0);
    let h = if wraps { 118.0 } else { 74.0 };
    paint_card(canvas, RectF::new(x, y, w, h), pal);

    let thumb = RectF::new(x + 16.0, y + 17.0, 40.0, 40.0);
    if let Some(bmp) = logo {
        draw_rounded_image(canvas, thumb, 12.0, bmp, 1.0);
    }
    canvas.stroke_rounded_rect(thumb, 12.0, pal.border, 1.0);

    let tx = thumb.right() + 12.0;
    let tw = if wraps { (w - 84.0).max(80.0) } else { (w - 76.0 - copy_w - open_w).max(80.0) };
    canvas.draw_text_ellipsis(RectF::new(tx, y + 16.0, tw, 18.0), title, text_style(13.5, 600, pal.text_primary));
    canvas.draw_text_ellipsis(
        RectF::new(tx, y + 37.0, tw, 16.0),
        url,
        text_style(11.5, 400, if pal.is_light { RgbaColor::rgb(0, 102, 204) } else { RgbaColor::rgb(90, 200, 250) }),
    );

    let (copy_x, open_x, btn_y) = if wraps {
        (x + 16.0, x + 16.0 + copy_w + 8.0, y + 68.0)
    } else {
        let ox = x + w - 16.0 - open_w;
        (ox - 8.0 - copy_w, ox, y + 20.0)
    };
    let copy_r = RectF::new(copy_x, btn_y, copy_w, 34.0);
    canvas.fill_rounded_rect(copy_r, 11.0, pal.control_bg);
    canvas.stroke_rounded_rect(copy_r, 11.0, pal.border, 1.0);
    draw_ui_icon(
        canvas,
        UiIcon::Copy,
        RectF::new(copy_r.x + 12.0, copy_r.center_y() - 6.5, 13.0, 13.0),
        if copied { RgbaColor::rgb(48, 209, 88) } else { pal.text_primary },
        2.0,
    );
    canvas.draw_text(RectF::new(copy_r.x + 30.0, copy_r.y, copy_w - 36.0, 34.0), copy_lbl, text_style(11.5, 500, pal.text_primary));
    hits.push(copy_r, HitAction::ContentAction(copy_act), true);

    let open_r = RectF::new(open_x, btn_y, open_w, 34.0);
    canvas.fill_rounded_rect(open_r, 11.0, open_bg);
    canvas.draw_text(RectF::new(open_r.x + 14.0, open_r.y, open_w - 38.0, 34.0), open_label, text_style(12.0, 600, RgbaColor::WHITE));
    draw_ui_icon(canvas, UiIcon::ExternalLink, RectF::new(open_r.right() - 23.0, open_r.center_y() - 6.5, 13.0, 13.0), RgbaColor::WHITE, 2.2);
    hits.push(open_r, HitAction::ContentAction(open_act), true);

    h + 16.0
}

pub fn paint_support_tab(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    w: f32,
    state: &SettingsWindowState,
    pal: &SettingsPalette,
    hits: &mut SettingsHitMap,
) -> f32 {
    let is_id = state.language == Language::Id;
    let start_y = y;
    let mut cy = y;

    // 1. Header Appreciation Banner
    let desc = if is_id {
        "Gili dikembangkan secara independen. Jika aplikasi ini membantu produktivitas harianmu, kamu bisa memberikan dukungan melalui Saweria, SociaBuzz, atau scan QRIS di bawah ini."
    } else {
        "Gili is independently built. If this app helps your daily workflow, you can support its continued development via Saweria, SociaBuzz, or by scanning the QRIS code below."
    };
    let desc_w = (w - 94.0).max(120.0);
    let mut dst = text_style(12.0, 400, pal.text_secondary);
    dst.no_wrap = false;
    dst.valign = VAlign::Top;
    let tm = canvas.measure_text(desc, dst, desc_w);
    let hdr_h = (32.0 + 18.0 + tm.height + 16.0).max(86.0);
    paint_card(canvas, RectF::new(x, cy, w, hdr_h), pal);

    let icon_r = RectF::new(x + 16.0, cy + 18.0, 44.0, 44.0);
    canvas.fill_rounded_rect(icon_r, 13.0, RgbaColor::rgb(255, 45, 85));
    draw_ui_icon(canvas, UiIcon::Heart, icon_r.inset(11.0, 11.0), RgbaColor::WHITE, 2.2);

    canvas.draw_text(
        RectF::new(icon_r.right() + 14.0, cy + 16.0, desc_w, 18.0),
        if is_id { "Dukung Pengembangan Gili" } else { "Support Gili Development" },
        text_style(14.0, 600, pal.text_primary),
    );
    canvas.draw_text(RectF::new(icon_r.right() + 14.0, cy + 38.0, desc_w, tm.height + 8.0), desc, dst);
    cy += hdr_h + 16.0;

    // 2. Saweria Card
    cy += paint_donation_link_card(
        canvas,
        x,
        cy,
        w,
        saweria_logo_bitmap(),
        "Saweria · payes",
        "https://saweria.co/payes",
        if is_id { "Buka Saweria" } else { "Open Saweria" },
        RgbaColor::rgb(0, 119, 237),
        "support:copy:saweria",
        "support:open:saweria",
        state.support.copied_target.as_deref() == Some("saweria"),
        is_id,
        pal,
        hits,
    );

    // 3. SociaBuzz Card
    cy += paint_donation_link_card(
        canvas,
        x,
        cy,
        w,
        sociabuzz_logo_bitmap(),
        "SociaBuzz · itsgili",
        "https://sociabuzz.com/itsgili/tribe",
        if is_id { "Buka SociaBuzz" } else { "Open SociaBuzz" },
        RgbaColor::rgb(4, 120, 87),
        "support:copy:sociabuzz",
        "support:open:sociabuzz",
        state.support.copied_target.as_deref() == Some("sociabuzz"),
        is_id,
        pal,
        hits,
    );

    // 4. QRIS Card
    let qris_h = 468.0;
    paint_card(canvas, RectF::new(x, cy, w, qris_h), pal);
    let q_badge = RectF::new(x + 16.0, cy + 16.0, 32.0, 32.0);
    canvas.fill_rounded_rect(q_badge, 10.0, RgbaColor::rgb(10, 132, 255));
    draw_ui_icon(canvas, UiIcon::QrCode, q_badge.inset(8.0, 8.0), RgbaColor::WHITE, 2.2);
    canvas.draw_text(
        RectF::new(q_badge.right() + 10.0, cy + 15.0, w - 160.0, 17.0),
        "QRIS · FYURL",
        text_style(13.0, 600, pal.text_primary),
    );
    canvas.draw_text(
        RectF::new(q_badge.right() + 10.0, cy + 33.0, w - 160.0, 15.0),
        if is_id { "NMID: ID1026570218432 • Mendukung semua Mobile Banking & E-Wallet" } else { "NMID: ID1026570218432 • Supports all Indonesian Mobile Banking & E-Wallets" },
        text_style(11.0, 400, pal.text_secondary),
    );

    let zoom_w = 88.0;
    let zoom_r = RectF::new(x + w - 16.0 - zoom_w, cy + 18.0, zoom_w, 30.0);
    canvas.fill_rounded_rect(zoom_r, 9.0, pal.control_bg);
    canvas.stroke_rounded_rect(zoom_r, 9.0, pal.border, 1.0);
    draw_ui_icon(canvas, UiIcon::Maximize2, RectF::new(zoom_r.x + 10.0, zoom_r.center_y() - 6.0, 12.0, 12.0), pal.text_primary, 2.0);
    canvas.draw_text(
        RectF::new(zoom_r.x + 27.0, zoom_r.y, zoom_w - 32.0, 30.0),
        if is_id { "Perbesar" } else { "Enlarge" },
        text_style(11.5, 500, pal.text_primary),
    );
    hits.push(zoom_r, HitAction::ContentAction("support:qris_zoom"), true);

    let (qr_w, qr_h) = if let Some(qr) = qris_support_bitmap() {
        let aspect = qr.height as f32 / qr.width.max(1) as f32;
        (290.0, (270.0 * aspect + 20.0).min(368.0))
    } else {
        (290.0, 348.0)
    };
    let qr_frame = RectF::new(x + (w - qr_w) * 0.5, cy + 68.0, qr_w, qr_h);
    canvas.fill_rounded_rect(qr_frame, 18.0, RgbaColor::WHITE);
    canvas.stroke_rounded_rect(qr_frame, 18.0, pal.border, 1.0);
    if let Some(qr) = qris_support_bitmap() {
        draw_rounded_image(canvas, qr_frame.inset(10.0, 10.0), 12.0, qr, 1.0);
    }
    hits.push(qr_frame, HitAction::ContentAction("support:qris_zoom"), true);

    let mut cap_st = text_style(11.0, 400, pal.text_secondary);
    cap_st.align = gili_native_gfx::geometry::TextAlign::Center;
    canvas.draw_text(
        RectF::new(x, qr_frame.bottom() + 8.0, w, 16.0),
        if is_id { "Klik gambar QRIS untuk tampilan ukuran penuh" } else { "Click the QRIS image for full-size view" },
        cap_st,
    );

    cy += qris_h + 16.0;
    cy - start_y
}
