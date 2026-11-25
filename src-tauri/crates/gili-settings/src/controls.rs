use crate::assets::{discord_logo_bitmap, draw_rounded_image, instagram_logo_bitmap};
use crate::icons::{draw_ui_icon, UiIcon};
use crate::model::{HitAction, Language, SettingsHitMap};
use gili_core::color::RgbaColor;
use gili_native_gfx::canvas::GfxCanvas;
use gili_native_gfx::geometry::{FontFamilyKind, PointF, RectF, TextAlign, TextStyle, VAlign};

#[derive(Debug, Clone, Copy)]
pub struct SettingsPalette {
    pub is_light: bool,
    pub window_bg: RgbaColor,
    pub titlebar_bg: RgbaColor,
    pub sidebar_bg: RgbaColor,
    pub border: RgbaColor,
    pub text_primary: RgbaColor,
    pub text_secondary: RgbaColor,
    pub text_muted: RgbaColor,
    pub chrome_icon: RgbaColor,
    pub item_hover: RgbaColor,
    pub input_bg: RgbaColor,
    pub input_border: RgbaColor,
    pub card_bg: RgbaColor,
    pub card_border: RgbaColor,
    pub row_hover: RgbaColor,
    pub active_blue: RgbaColor,
    pub active_blue_glow: RgbaColor,
    pub control_bg: RgbaColor,
}

impl SettingsPalette {
    pub fn from_light(is_light: bool) -> Self {
        if is_light {
            Self {
                is_light: true,
                window_bg: RgbaColor::rgb(245, 245, 247),
                titlebar_bg: RgbaColor::new(235, 235, 239, 0.95),
                sidebar_bg: RgbaColor::new(242, 242, 247, 0.95),
                border: RgbaColor::new(0, 0, 0, 0.08),
                text_primary: RgbaColor::rgb(23, 23, 23),
                text_secondary: RgbaColor::rgb(115, 115, 115),
                text_muted: RgbaColor::rgb(163, 163, 163),
                chrome_icon: RgbaColor::rgb(82, 82, 82),
                item_hover: RgbaColor::new(0, 0, 0, 0.05),
                input_bg: RgbaColor::new(255, 255, 255, 0.80),
                input_border: RgbaColor::new(0, 0, 0, 0.08),
                card_bg: RgbaColor::WHITE,
                card_border: RgbaColor::new(0, 0, 0, 0.08),
                row_hover: RgbaColor::new(0, 0, 0, 0.03),
                active_blue: RgbaColor::rgb(10, 132, 255),
                active_blue_glow: RgbaColor::new(10, 132, 255, 0.30),
                control_bg: RgbaColor::new(0, 0, 0, 0.06),
            }
        } else {
            Self {
                is_light: false,
                window_bg: RgbaColor::rgb(12, 12, 16),
                titlebar_bg: RgbaColor::new(20, 20, 25, 0.95),
                sidebar_bg: RgbaColor::new(18, 18, 22, 0.95),
                border: RgbaColor::new(255, 255, 255, 0.07),
                text_primary: RgbaColor::WHITE,
                text_secondary: RgbaColor::rgb(161, 161, 170),
                text_muted: RgbaColor::rgb(113, 113, 122),
                chrome_icon: RgbaColor::rgb(161, 161, 170),
                item_hover: RgbaColor::new(255, 255, 255, 0.06),
                input_bg: RgbaColor::new(255, 255, 255, 0.05),
                input_border: RgbaColor::new(255, 255, 255, 0.08),
                card_bg: RgbaColor::rgb(18, 19, 24),
                card_border: RgbaColor::new(255, 255, 255, 0.07),
                row_hover: RgbaColor::new(255, 255, 255, 0.035),
                active_blue: RgbaColor::rgb(10, 132, 255),
                active_blue_glow: RgbaColor::new(10, 132, 255, 0.30),
                control_bg: RgbaColor::new(255, 255, 255, 0.08),
            }
        }
    }
}

pub fn text_style(size: f32, weight: u32, color: RgbaColor) -> TextStyle {
    TextStyle {
        family: FontFamilyKind::Sans,
        size,
        weight,
        color,
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.0,
        no_wrap: true,
    }
}

pub fn paint_section_label(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    w: f32,
    label: &str,
    pal: &SettingsPalette,
) -> f32 {
    let mut style = text_style(11.0, 600, pal.text_secondary);
    style.tracking_em = 0.06;
    canvas.draw_text_ellipsis(
        RectF::new(x + 4.0, y, w - 8.0, 16.5),
        &label.to_uppercase(),
        style,
    );
    16.5 + 8.0
}

pub fn paint_card(canvas: &mut GfxCanvas<'_>, rect: RectF, pal: &SettingsPalette) {
    let shadow = if pal.is_light {
        RgbaColor::new(0, 0, 0, 0.03)
    } else {
        RgbaColor::new(0, 0, 0, 0.28)
    };
    paint_soft_shadow(canvas, rect, 18.0, 4.0, 14.0, shadow);
    canvas.fill_rounded_rect(rect, 18.0, pal.card_bg);
    canvas.stroke_rounded_rect(rect, 18.0, pal.card_border, 1.0);
}

pub fn row_height_for_text(
    canvas: &GfxCanvas<'_>,
    w: f32,
    subtitle: Option<&str>,
    control_w: f32,
) -> f32 {
    let Some(sub) = subtitle else {
        return 52.0;
    };
    let text_w = (w - 28.0 - 44.0 - control_w - 16.0).max(80.0);
    let mut st = text_style(11.0, 400, RgbaColor::WHITE);
    st.no_wrap = false;
    let tm = canvas.measure_text(sub, st, text_w);
    let inner_h = 16.5 + 2.0 + tm.height.max(15.5);
    (inner_h + 20.5).max(54.5)
}

#[allow(clippy::too_many_arguments)]
pub fn paint_setting_row<F>(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    w: f32,
    icon: UiIcon,
    icon_bg: RgbaColor,
    icon_fg: RgbaColor,
    title: &str,
    subtitle: Option<&str>,
    control_w: f32,
    pal: &SettingsPalette,
    draw_control: F,
) -> f32
where
    F: FnOnce(&mut GfxCanvas<'_>, f32, f32),
{
    let h = row_height_for_text(canvas, w, subtitle, control_w);
    let row = RectF::new(x, y, w, h);

    let badge = RectF::new(x + 14.0, row.center_y() - 16.0, 32.0, 32.0);
    canvas.fill_rounded_rect(badge, 9.0, icon_bg);
    draw_ui_icon(canvas, icon, badge.inset(7.0, 7.0), icon_fg, 2.0);

    let tx = badge.right() + 12.0;
    let tw = (w - 28.0 - 44.0 - control_w - 16.0).max(60.0);
    let title_color = if pal.is_light {
        RgbaColor::rgb(23, 23, 23)
    } else {
        RgbaColor::rgb(244, 244, 245)
    };

    if let Some(sub) = subtitle {
        let mut st_sub = text_style(11.0, 400, pal.text_secondary);
        st_sub.no_wrap = false;
        st_sub.valign = VAlign::Top;
        let tm = canvas.measure_text(sub, st_sub, tw);
        let block_h = 16.25 + 2.0 + tm.height;
        let top_y = row.center_y() - block_h * 0.5;
        canvas.draw_text_ellipsis(RectF::new(tx, top_y, tw, 16.25), title, text_style(13.0, 600, title_color));
        canvas.draw_text(RectF::new(tx, top_y + 18.25, tw, tm.height + 4.0), sub, st_sub);
    } else {
        canvas.draw_text_ellipsis(RectF::new(tx, row.y, tw, h), title, text_style(13.0, 600, title_color));
    }

    let right_x = row.right() - 14.0;
    draw_control(canvas, right_x, row.center_y());
    h
}

pub fn paint_ios_switch(
    canvas: &mut GfxCanvas<'_>,
    rect: RectF,
    checked: bool,
    active_blue: bool,
    disabled: bool,
) {
    let opacity = if disabled { 0.40 } else { 1.0 };
    if disabled {
        canvas.push_layer_opacity(rect, opacity);
    }
    let r = rect.h * 0.5;
    let track = if checked {
        if active_blue {
            RgbaColor::rgb(0, 122, 255)
        } else {
            RgbaColor::rgb(52, 199, 89)
        }
    } else {
        RgbaColor::new(57, 57, 61, 0.80)
    };
    canvas.fill_rounded_rect(rect, r, track);

    let knob_d = rect.h - 4.0;
    let knob_x = if checked {
        rect.right() - knob_d - 2.0
    } else {
        rect.x + 2.0
    };
    let center = PointF::new(knob_x + knob_d * 0.5, rect.center_y());
    canvas.fill_circle(PointF::new(center.x, center.y + 1.0), knob_d * 0.5, RgbaColor::new(0, 0, 0, 0.25));
    canvas.fill_circle(center, knob_d * 0.5, RgbaColor::WHITE);
    if disabled {
        canvas.pop_layer();
    }
}

pub fn measure_segmented_width(canvas: &GfxCanvas<'_>, options: &[&str]) -> f32 {
    let st = text_style(11.0, 600, RgbaColor::WHITE);
    let inner: f32 = options
        .iter()
        .map(|lbl| canvas.measure_text(lbl, st, 200.0).width.ceil() + 18.0)
        .sum();
    inner + 8.0
}

pub fn paint_segmented_control(
    canvas: &mut GfxCanvas<'_>,
    right_x: f32,
    center_y: f32,
    options: &[&str],
    active_idx: usize,
    action_ids: Option<&[&'static str]>,
    hits: &mut SettingsHitMap,
) -> RectF {
    let st_active = text_style(11.0, 600, RgbaColor::WHITE);
    let st_idle = text_style(11.0, 500, RgbaColor::new(255, 255, 255, 0.50));
    let widths: Vec<f32> = options
        .iter()
        .map(|lbl| canvas.measure_text(lbl, st_active, 200.0).width.ceil() + 18.0)
        .collect();
    let total_w: f32 = widths.iter().sum::<f32>() + 8.0;
    let h = 30.5;
    let rect = RectF::new(right_x - total_w, center_y - h * 0.5, total_w, h);

    canvas.fill_rounded_rect(rect, 10.0, RgbaColor::new(0, 0, 0, 0.50));
    canvas.stroke_rounded_rect(rect, 10.0, RgbaColor::new(255, 255, 255, 0.10), 1.0);

    let mut bx = rect.x + 4.0;
    let by = rect.y + 3.5;
    let bh = h - 7.0;
    for (idx, (lbl, bw)) in options.iter().zip(widths.iter()).enumerate() {
        let brect = RectF::new(bx, by, *bw, bh);
        let active = idx == active_idx;
        if active {
            canvas.fill_rounded_rect(brect, 7.0, RgbaColor::new(255, 255, 255, 0.20));
            canvas.stroke_rounded_rect(brect, 7.0, RgbaColor::new(255, 255, 255, 0.15), 1.0);
        }
        let mut tstyle = if active { st_active } else { st_idle };
        tstyle.align = TextAlign::Center;
        canvas.draw_text(brect, lbl, tstyle);
        if let Some(ids) = action_ids.and_then(|s| s.get(idx)) {
            hits.push(brect, HitAction::ContentAction(ids), true);
        }
        bx += *bw;
    }
    rect
}

pub fn paint_pill_button(
    canvas: &mut GfxCanvas<'_>,
    right_x: f32,
    center_y: f32,
    label: &str,
    bg: RgbaColor,
    fg: RgbaColor,
    border: Option<RgbaColor>,
) -> RectF {
    let st = text_style(12.0, 500, fg);
    let tw = canvas.measure_text(label, st, 220.0).width.ceil();
    let bw = tw + 28.0;
    let bh = 30.0;
    let rect = RectF::new(right_x - bw, center_y - bh * 0.5, bw, bh);
    canvas.fill_rounded_rect(rect, bh * 0.5, bg);
    if let Some(bc) = border {
        canvas.stroke_rounded_rect(rect, bh * 0.5, bc, 1.0);
    }
    let mut cstyle = st;
    cstyle.align = TextAlign::Center;
    canvas.draw_text(rect, label, cstyle);
    rect
}

pub fn paint_slider(
    canvas: &mut GfxCanvas<'_>,
    rect: RectF,
    ratio: f32,
    track_bg: RgbaColor,
    accent: RgbaColor,
) {
    let track_h = 6.0;
    let ty = rect.center_y() - track_h * 0.5;
    let track = RectF::new(rect.x, ty, rect.w, track_h);
    canvas.fill_rounded_rect(track, 3.0, track_bg);
    let clamped = ratio.clamp(0.0, 1.0);
    if clamped > 0.01 {
        let fill_w = (rect.w * clamped).max(track_h);
        canvas.fill_rounded_rect(RectF::new(rect.x, ty, fill_w, track_h), 3.0, accent);
    }
    let thumb_x = rect.x + clamped * (rect.w - 14.0) + 7.0;
    canvas.fill_circle(PointF::new(thumb_x, rect.center_y()), 7.0, accent);
}

pub fn paint_soft_shadow(
    canvas: &mut GfxCanvas<'_>,
    inner: RectF,
    radius: f32,
    dy: f32,
    blur: f32,
    color: RgbaColor,
) {
    let steps = 3;
    for i in 1..=steps {
        let t = i as f32 / steps as f32;
        let expand = blur * 0.45 * t;
        let outer = RectF::new(
            inner.x - expand,
            inner.y + dy - expand * 0.6,
            inner.w + expand * 2.0,
            inner.h + expand * 2.0,
        );
        let alpha = color.a * (1.0 - t * 0.72) / steps as f32 * 1.3;
        canvas.fill_rounded_rect_excluding(
            outer,
            radius + expand,
            inner,
            radius,
            color.with_alpha(alpha),
        );
    }
}

pub fn paint_pro_banner(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    w: f32,
    context: &str,
    is_locked: bool,
    language: Language,
    pal: &SettingsPalette,
    hits: &mut SettingsHitMap,
) -> f32 {
    let is_id = language == Language::Id;
    if !is_locked {
        let bh = 54.0;
        let rect = RectF::new(x, y, w, bh);
        let bg = if pal.is_light {
            RgbaColor::new(16, 185, 129, 0.10)
        } else {
            RgbaColor::rgb(13, 31, 27)
        };
        canvas.fill_rounded_rect(rect, 15.0, bg);
        canvas.stroke_rounded_rect(rect, 15.0, RgbaColor::new(16, 185, 129, 0.30), 1.0);
        let badge = RectF::new(x + 14.0, y + 11.0, 32.0, 32.0);
        canvas.fill_rounded_rect(badge, 10.0, RgbaColor::new(16, 185, 129, 0.18));
        draw_ui_icon(canvas, UiIcon::CheckCircle2, badge.inset(7.0, 7.0), RgbaColor::rgb(52, 211, 153), 2.2);
        let title = if is_id { "Gili Pro Aktif" } else { "Gili Pro Active" };
        let sub = if is_id {
            "Taskbar, StandBy & 34 Widget Desktop terbuka penuh"
        } else {
            "Taskbar, StandBy & 34 Desktop Widgets unlocked"
        };
        canvas.draw_text(RectF::new(badge.right() + 10.0, y + 9.0, w - 160.0, 17.0), title, text_style(12.5, 700, pal.text_primary));
        canvas.draw_text_ellipsis(RectF::new(badge.right() + 10.0, y + 27.0, w - 160.0, 15.0), sub, text_style(11.0, 400, pal.text_secondary));
        let btn = paint_pill_button(
            canvas,
            x + w - 14.0,
            y + bh * 0.5,
            if is_id { "Segarkan" } else { "Refresh" },
            if pal.is_light { RgbaColor::new(0, 0, 0, 0.06) } else { RgbaColor::new(255, 255, 255, 0.09) },
            pal.text_primary,
            Some(pal.border),
        );
        hits.push(btn, HitAction::ContentAction("pro:restore"), true);
        return bh + 12.0;
    }

    let bh = 322.0;
    let rect = RectF::new(x, y, w, bh);
    let shadow = if pal.is_light { RgbaColor::new(37, 99, 235, 0.08) } else { RgbaColor::new(0, 0, 0, 0.34) };
    paint_soft_shadow(canvas, rect, 16.0, 4.0, 14.0, shadow);

    let bg = if pal.is_light { RgbaColor::rgb(245, 248, 255) } else { RgbaColor::rgb(17, 22, 34) };
    canvas.fill_rounded_rect(rect, 16.0, bg);
    let border = if pal.is_light { RgbaColor::new(59, 130, 246, 0.25) } else { RgbaColor::new(59, 130, 246, 0.28) };
    canvas.stroke_rounded_rect(rect, 16.0, border, 1.0);

    let px = x + 18.0;
    let pw = w - 36.0;
    let mut py = y + 20.0;

    // Top row: store badge on left + purchase summary on right
    let store_pill = RectF::new(px, py, 240.0, 24.0);
    canvas.fill_rounded_rect(
        store_pill,
        12.0,
        if pal.is_light { RgbaColor::new(37, 99, 235, 0.12) } else { RgbaColor::new(56, 130, 246, 0.16) },
    );
    canvas.stroke_rounded_rect(store_pill, 12.0, RgbaColor::new(56, 130, 246, 0.25), 1.0);
    draw_ui_icon(canvas, UiIcon::Lock, RectF::new(px + 9.0, py + 6.0, 11.0, 11.0), RgbaColor::rgb(96, 165, 250), 2.0);
    canvas.draw_text(
        RectF::new(px + 25.0, py, 210.0, 24.0),
        "Microsoft Store Add-on · Gili Pro Bundle",
        text_style(10.5, 600, RgbaColor::rgb(96, 165, 250)),
    );

    let mut right_lbl = text_style(10.5, 500, pal.text_secondary);
    right_lbl.align = TextAlign::Right;
    canvas.draw_text(
        RectF::new(x + w - 18.0 - 250.0, py, 250.0, 24.0),
        if is_id { "Beli sekali · Taskbar + StandBy + Widget" } else { "One-time purchase · Taskbar + StandBy + Widgets" },
        right_lbl,
    );

    py += 34.0;
    let headline = match (context, is_id) {
        ("standby", true) => "Aktifkan StandBy Desk Display dengan Gili Pro",
        ("standby", false) => "Unlock StandBy Desk Display with Gili Pro",
        ("widgets", true) => "Aktifkan 34 Widget Desktop Native dengan Gili Pro",
        ("widgets", false) => "Unlock 34 Native Desktop Widgets with Gili Pro",
        (_, true) => "Aktifkan Taskbar, StandBy & Widget dengan Gili Pro",
        (_, false) => "Unlock Taskbar, StandBy & Widgets with Gili Pro",
    };
    canvas.draw_text(RectF::new(px, py, pw, 20.0), headline, text_style(14.5, 700, pal.text_primary));

    py += 24.0;
    let desc = match (context, is_id) {
        ("standby", true) => "Semua pengaturan tampilan jam dan widget StandBy bisa dicoba terlebih dahulu. Satu pembelian Gili Pro membuka StandBy, Taskbar, serta Widget Desktop dalam satu paket.",
        ("standby", false) => "You can configure every StandBy clock face and layout right here. One Gili Pro bundle purchase unlocks StandBy, Taskbar, and Desktop Widgets together.",
        ("widgets", true) => "Jelajahi Galeri dan pratinjau warna sepuasnya di sini. Satu pembelian Gili Pro langsung membuka Widget Desktop Direct2D, Taskbar, dan StandBy dalam satu paket.",
        ("widgets", false) => "Explore the Widget Gallery and theme previews freely right here. One Gili Pro bundle unlocks Direct2D Desktop Widgets, Taskbar, and StandBy together.",
        (_, true) => "Semua pengaturan desain, modul, dan Live Preview tetap bisa dicoba di halaman ini. Pembelian satu kali paket Gili Pro membuka aktivasi Taskbar, mode StandBy, dan 34 Widget Desktop.",
        (_, false) => "Every layout option, module, and Live Preview stays open to explore. A single one-time Gili Pro purchase unlocks live Taskbar docking, StandBy display, and all 34 Desktop Widgets.",
    };
    let mut dst = text_style(11.5, 400, pal.text_secondary);
    dst.no_wrap = false;
    dst.valign = VAlign::Top;
    canvas.draw_text(RectF::new(px, py, pw, 36.0), desc, dst);

    // Left-aligned action buttons row: [Buy Gili Pro] + [Restore Purchase]
    py += 38.0;
    let buy_w = 114.0;
    let buy_rect = RectF::new(px, py, buy_w, 33.0);
    canvas.fill_rounded_rect(buy_rect, 9.0, RgbaColor::rgb(37, 99, 235));
    draw_ui_icon(canvas, UiIcon::Lock, RectF::new(px + 12.0, py + 10.0, 13.0, 13.0), RgbaColor::WHITE, 2.0);
    canvas.draw_text(
        RectF::new(px + 30.0, py, buy_w - 38.0, 33.0),
        if is_id { "Beli Gili Pro" } else { "Buy Gili Pro" },
        text_style(12.0, 700, RgbaColor::WHITE),
    );
    hits.push(buy_rect, HitAction::ContentAction("pro:buy"), true);

    let res_w = 136.0;
    let res_rect = RectF::new(buy_rect.right() + 10.0, py, res_w, 33.0);
    canvas.fill_rounded_rect(res_rect, 9.0, if pal.is_light { RgbaColor::new(0, 0, 0, 0.05) } else { RgbaColor::new(255, 255, 255, 0.07) });
    canvas.stroke_rounded_rect(res_rect, 9.0, pal.border, 1.0);
    draw_ui_icon(canvas, UiIcon::RefreshCw, RectF::new(res_rect.x + 12.0, py + 10.0, 13.0, 13.0), pal.text_secondary, 2.0);
    canvas.draw_text(
        RectF::new(res_rect.x + 30.0, py, res_w - 38.0, 33.0),
        if is_id { "Pulihkan Lisensi" } else { "Restore Purchase" },
        text_style(12.0, 600, pal.text_primary),
    );
    hits.push(res_rect, HitAction::ContentAction("pro:restore"), true);

    // Help copy + Contact links + Redeem row
    py += 46.0;
    canvas.fill_rect(RectF::new(px, py, pw, 1.0), pal.border);
    py += 14.0;
    let help = if is_id {
        "Kesulitan membeli di Microsoft Store? Hubungi developer untuk pembayaran langsung dan dapatkan kode redeem (lalu klik Pulihkan Lisensi)."
    } else {
        "Having trouble purchasing Pro on Microsoft Store? Message the developer for direct payment to receive a Microsoft Store redeem code (then click Restore Purchase)."
    };
    let mut hst = text_style(10.5, 400, pal.text_secondary);
    hst.no_wrap = false;
    hst.valign = VAlign::Top;
    canvas.draw_text(RectF::new(px, py, pw, 32.0), help, hst);

    py += 38.0;
    let dc_rect = RectF::new(px, py, 146.0, 29.0);
    canvas.fill_rounded_rect(dc_rect, 8.0, if pal.is_light { RgbaColor::new(0, 0, 0, 0.04) } else { RgbaColor::new(255, 255, 255, 0.06) });
    canvas.stroke_rounded_rect(dc_rect, 8.0, pal.border, 1.0);
    if let Some(dc) = discord_logo_bitmap() {
        draw_rounded_image(canvas, RectF::new(dc_rect.x + 8.0, py + 6.5, 16.0, 16.0), 4.0, dc, 1.0);
    }
    canvas.draw_text(RectF::new(dc_rect.x + 28.0, py, 98.0, 29.0), "Discord: kaixerrs", text_style(11.0, 600, pal.text_primary));
    draw_ui_icon(canvas, UiIcon::ExternalLink, RectF::new(dc_rect.right() - 19.0, py + 9.0, 11.0, 11.0), pal.text_secondary, 2.0);
    hits.push(dc_rect, HitAction::ContentAction("pro:discord"), true);

    let ig_rect = RectF::new(dc_rect.right() + 8.0, py, 158.0, 29.0);
    canvas.fill_rounded_rect(ig_rect, 8.0, if pal.is_light { RgbaColor::new(0, 0, 0, 0.04) } else { RgbaColor::new(255, 255, 255, 0.06) });
    canvas.stroke_rounded_rect(ig_rect, 8.0, pal.border, 1.0);
    if let Some(ig) = instagram_logo_bitmap() {
        draw_rounded_image(canvas, RectF::new(ig_rect.x + 8.0, py + 6.5, 16.0, 16.0), 4.0, ig, 1.0);
    }
    canvas.draw_text(RectF::new(ig_rect.x + 28.0, py, 112.0, 29.0), "Instagram: @faizngraha", text_style(11.0, 600, pal.text_primary));
    draw_ui_icon(canvas, UiIcon::ExternalLink, RectF::new(ig_rect.right() - 19.0, py + 9.0, 11.0, 11.0), pal.text_secondary, 2.0);
    hits.push(ig_rect, HitAction::ContentAction("pro:instagram"), true);

    let redeem_rect = RectF::new(px, py + 36.0, 166.0, 29.0);
    canvas.fill_rounded_rect(redeem_rect, 8.0, if pal.is_light { RgbaColor::new(0, 0, 0, 0.04) } else { RgbaColor::new(255, 255, 255, 0.06) });
    canvas.stroke_rounded_rect(redeem_rect, 8.0, pal.border, 1.0);
    canvas.draw_text(RectF::new(redeem_rect.x + 10.0, redeem_rect.y, 134.0, 29.0), "Redeem Code (Microsoft)", text_style(11.0, 600, pal.text_primary));
    draw_ui_icon(canvas, UiIcon::ExternalLink, RectF::new(redeem_rect.right() - 19.0, redeem_rect.y + 9.0, 11.0, 11.0), pal.text_secondary, 2.0);
    hits.push(redeem_rect, HitAction::ContentAction("pro:redeem"), true);

    bh + 18.0
}
