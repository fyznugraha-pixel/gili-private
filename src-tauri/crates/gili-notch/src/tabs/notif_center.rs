use crate::icons::draw_bell_icon;
use crate::model::{DecodedBitmap, NotchHitAction, NotchHitMap};
use gili_core::color::RgbaColor;
use gili_native_gfx::canvas::GfxCanvas;
use gili_native_gfx::geometry::{FontFamilyKind, PointF, RectF, TextAlign, TextStyle, VAlign};

#[derive(Debug, Clone)]
pub struct NotifCenterCard {
    pub app_name: String,
    pub title: String,
    pub body: String,
    pub time_label: String,
    pub read: bool,
    pub badge_bg: RgbaColor,
    pub badge_fg: RgbaColor,
    pub logo: Option<DecodedBitmap>,
}

#[derive(Debug, Clone)]
pub struct NotifAppStat {
    pub app_name: String,
    pub count: u32,
    pub badge_bg: RgbaColor,
    pub badge_fg: RgbaColor,
    pub logo: Option<DecodedBitmap>,
}

#[derive(Debug, Clone)]
pub struct NotifCenterTabState {
    pub total_count: u32,
    pub unread_count: u32,
    pub dnd_active: bool,
    pub items: Vec<NotifCenterCard>,
    pub per_app: Vec<NotifAppStat>,
}

impl Default for NotifCenterTabState {
    fn default() -> Self {
        Self {
            total_count: 3,
            unread_count: 2,
            dnd_active: false,
            items: vec![
                NotifCenterCard {
                    app_name: "Slack".into(),
                    title: "Slack · Design Team".into(),
                    body: "New mockup uploaded for Gili Native verification.".into(),
                    time_label: "09:38".into(),
                    read: false,
                    badge_bg: RgbaColor::new(74, 21, 75, 0.35),
                    badge_fg: RgbaColor::rgb(232, 121, 249),
                    logo: None,
                },
                NotifCenterCard {
                    app_name: "Discord".into(),
                    title: "Discord".into(),
                    body: "@faiz build passed on feat/native-migration".into(),
                    time_label: "09:15".into(),
                    read: false,
                    badge_bg: RgbaColor::new(88, 101, 242, 0.25),
                    badge_fg: RgbaColor::rgb(129, 140, 248),
                    logo: None,
                },
                NotifCenterCard {
                    app_name: "System".into(),
                    title: "System".into(),
                    body: "Battery reached 88% while charging.".into(),
                    time_label: "08:40".into(),
                    read: true,
                    badge_bg: RgbaColor::new(255, 255, 255, 0.08),
                    badge_fg: RgbaColor::rgb(161, 161, 170),
                    logo: None,
                },
            ],
            per_app: vec![
                NotifAppStat {
                    app_name: "Slack".into(),
                    count: 1,
                    badge_bg: RgbaColor::new(74, 21, 75, 0.35),
                    badge_fg: RgbaColor::rgb(232, 121, 249),
                    logo: None,
                },
                NotifAppStat {
                    app_name: "Discord".into(),
                    count: 1,
                    badge_bg: RgbaColor::new(88, 101, 242, 0.25),
                    badge_fg: RgbaColor::rgb(129, 140, 248),
                    logo: None,
                },
                NotifAppStat {
                    app_name: "System".into(),
                    count: 1,
                    badge_bg: RgbaColor::new(255, 255, 255, 0.08),
                    badge_fg: RgbaColor::rgb(161, 161, 170),
                    logo: None,
                },
            ],
        }
    }
}

fn draw_trash(canvas: &mut GfxCanvas<'_>, rect: RectF, color: RgbaColor) {
    let x = rect.x;
    let y = rect.y;
    let w = rect.w;
    let h = rect.h;
    canvas.draw_line(PointF::new(x + w * 0.14, y + h * 0.26), PointF::new(x + w * 0.86, y + h * 0.26), color, 1.15, true);
    canvas.draw_line(PointF::new(x + w * 0.36, y + h * 0.14), PointF::new(x + w * 0.64, y + h * 0.14), color, 1.15, true);
    canvas.stroke_rounded_rect(RectF::new(x + w * 0.22, y + h * 0.26, w * 0.56, h * 0.60), 1.2, color, 1.15);
}

fn draw_moon_icon(canvas: &mut GfxCanvas<'_>, rect: RectF, color: RgbaColor) {
    let c = PointF::new(rect.center_x(), rect.center_y());
    let r = rect.w.min(rect.h) * 0.42;
    canvas.draw_arc(c, r, 35.0, 260.0, color, 1.6, true);
    canvas.draw_arc(PointF::new(c.x + r * 0.45, c.y - r * 0.32), r * 0.68, 70.0, 185.0, color, 1.5, true);
}

fn draw_app_badge(
    canvas: &mut GfxCanvas<'_>,
    rect: RectF,
    radius: f32,
    bg: RgbaColor,
    fg: RgbaColor,
    logo: Option<&DecodedBitmap>,
    icon_size: f32,
) {
    canvas.fill_rounded_rect(rect, radius, bg);
    if let Some(bmp) = logo {
        let dst = RectF::new(
            rect.center_x() - icon_size * 0.5,
            rect.center_y() - icon_size * 0.5,
            icon_size,
            icon_size,
        );
        canvas.draw_bitmap_bgra(dst, bmp.width, bmp.height, &bmp.bgra_premul, 1.0);
    } else {
        let ir = RectF::new(
            rect.center_x() - icon_size * 0.5,
            rect.center_y() - icon_size * 0.5,
            icon_size,
            icon_size,
        );
        draw_bell_icon(canvas, ir, fg, 1.3);
    }
}

/// Exact port of `NotificationCenterPanel.tsx` inside expanded `PanelFrame` (`680x376`).
pub fn paint_notif_center_tab(
    canvas: &mut GfxCanvas<'_>,
    content_rect: RectF,
    state: &NotifCenterTabState,
    _is_light: bool,
    hit_map: &mut NotchHitMap,
) {
    // Outer `px-6 pt-1 pb-4`
    let inner = RectF::new(
        content_rect.x + 24.0,
        content_rect.y + 4.0,
        (content_rect.w - 48.0).max(0.0),
        (content_rect.h - 20.0).max(0.0),
    );

    // 1. Top Category Filter Row (`mb-3 = 12px`, `h = 29px`)
    let bar_h = 29.0;
    let bar_cy = inner.y + bar_h * 0.5;

    let pills: [(&str, Option<u32>, bool); 5] = [
        ("All", Some(state.total_count), true),
        ("Unread", if state.unread_count > 0 { Some(state.unread_count) } else { None }, false),
        ("Reminders", None, false),
        ("Messages", None, false),
        ("System", None, false),
    ];
    let mut px = inner.x;
    for (lbl, cnt, active) in pills {
        let ls = TextStyle {
            family: FontFamilyKind::Sans,
            size: 11.0,
            weight: 500,
            color: if active { RgbaColor::WHITE } else { RgbaColor::new(255, 255, 255, 0.70) },
            align: TextAlign::Left,
            valign: VAlign::Center,
            tabular_nums: false,
            tracking_em: 0.0,
            no_wrap: true,
        };
        let lw = canvas.measure_text(lbl, ls, 100.0).width;
        let cs = TextStyle {
            family: FontFamilyKind::Sans,
            size: 10.0,
            weight: 400,
            color: if active { RgbaColor::new(255, 255, 255, 0.90) } else { RgbaColor::new(255, 255, 255, 0.50) },
            align: TextAlign::Left,
            valign: VAlign::Center,
            tabular_nums: true,
            tracking_em: 0.0,
            no_wrap: true,
        };
        let cnt_str = cnt.map(|n| n.to_string());
        let cw = cnt_str.as_ref().map(|s| 6.0 + canvas.measure_text(s, cs, 30.0).width).unwrap_or(0.0);
        let pw = (24.0 + lw + cw).ceil();
        let pr = RectF::new(px, bar_cy - 12.0, pw, 24.0);
        if active {
            canvas.fill_rounded_rect(pr, 12.0, RgbaColor::rgb(37, 99, 235));
        } else {
            canvas.fill_rounded_rect(pr, 12.0, RgbaColor::new(255, 255, 255, 0.06));
            canvas.stroke_rounded_rect(pr.inset(0.5, 0.5), 11.5, RgbaColor::new(255, 255, 255, 0.10), 1.0);
        }
        canvas.draw_text(RectF::new(pr.x + 12.0, pr.y, lw + 4.0, 24.0), lbl, ls);
        if let Some(cs_txt) = &cnt_str {
            canvas.draw_text(RectF::new(pr.x + 12.0 + lw + 6.0, pr.y, 24.0, 24.0), cs_txt, cs);
        }
        px = pr.right() + 6.0;
    }

    // Global Actions right: [Mark read] [Trash]
    let del_r = RectF::new(inner.right() - 24.0, bar_cy - 12.0, 24.0, 24.0);
    canvas.fill_circle(PointF::new(del_r.center_x(), del_r.center_y()), 12.0, RgbaColor::new(255, 255, 255, 0.06));
    canvas.stroke_circle(PointF::new(del_r.center_x(), del_r.center_y()), 11.5, RgbaColor::new(255, 255, 255, 0.10), 1.0);
    draw_trash(canvas, del_r.inset(6.5, 6.5), RgbaColor::new(255, 255, 255, 0.60));
    hit_map.push(del_r, NotchHitAction::TabAction("notif:clear".into()));

    if state.unread_count > 0 {
        let mr_s = TextStyle {
            family: FontFamilyKind::Sans,
            size: 10.0,
            weight: 400,
            color: RgbaColor::new(255, 255, 255, 0.70),
            align: TextAlign::Left,
            valign: VAlign::Center,
            tabular_nums: false,
            tracking_em: 0.0,
            no_wrap: true,
        };
        let mw = canvas.measure_text("Mark read", mr_s, 80.0).width;
        let pw = (16.0 + 11.0 + 4.0 + mw).ceil();
        let mr_r = RectF::new(del_r.x - 6.0 - pw, bar_cy - 12.0, pw, 24.0);
        canvas.fill_rounded_rect(mr_r, 12.0, RgbaColor::new(255, 255, 255, 0.06));
        canvas.stroke_rounded_rect(mr_r.inset(0.5, 0.5), 11.5, RgbaColor::new(255, 255, 255, 0.10), 1.0);
        // CheckCheck mini glyph
        let chk = RgbaColor::rgb(96, 165, 250);
        canvas.draw_polyline(
            &[
                PointF::new(mr_r.x + 8.5, bar_cy),
                PointF::new(mr_r.x + 11.0, bar_cy + 2.5),
                PointF::new(mr_r.x + 15.5, bar_cy - 2.5),
            ],
            chk,
            1.2,
            true,
            false,
        );
        canvas.draw_text(RectF::new(mr_r.x + 23.0, mr_r.y, mw + 4.0, 24.0), "Mark read", mr_s);
        hit_map.push(mr_r, NotchHitAction::TabAction("notif:mark_read".into()));
    }

    // 2. Main 2-Column Body (`gap-4 = 16px`)
    let body_y = inner.y + bar_h + 13.0;
    let body_h = (inner.bottom() - body_y).max(100.0);
    let side_w = 195.0_f32;
    let list_w = (inner.w - side_w - 16.0).max(200.0);

    // 2a. Left Column: TODAY + Notification Cards
    let list_r = RectF::new(inner.x, body_y, list_w, body_h);
    canvas.push_clip_rect(list_r);

    let grp_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 10.0,
        weight: 700,
        color: RgbaColor::new(255, 255, 255, 0.40),
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.10,
        no_wrap: true,
    };
    canvas.draw_text(RectF::new(list_r.x + 4.0, list_r.y + 4.0, 120.0, 16.0), "TODAY", grp_s);

    let mut cy = list_r.y + 28.0;
    for item in &state.items {
        if cy >= list_r.bottom() {
            break;
        }
        let card_h = 66.0_f32;
        let cr = RectF::new(list_r.x, cy, list_r.w - 4.0, card_h);
        let (bg, border) = if item.read {
            (RgbaColor::new(255, 255, 255, 0.03), RgbaColor::new(255, 255, 255, 0.06))
        } else {
            (RgbaColor::new(255, 255, 255, 0.07), RgbaColor::new(255, 255, 255, 0.15))
        };
        canvas.fill_rounded_rect(cr, 16.0, bg);
        canvas.stroke_rounded_rect(cr.inset(0.5, 0.5), 15.5, border, 1.0);

        let cin = cr.inset(11.0, 10.0);
        draw_app_badge(
            canvas,
            RectF::new(cin.x, cin.y, 32.0, 32.0),
            12.0,
            item.badge_bg,
            item.badge_fg,
            item.logo.as_ref(),
            17.0,
        );

        let tx = cin.x + 44.0;
        let del_c = PointF::new(cin.right() - 10.0, cin.y + 10.0);
        canvas.fill_circle(del_c, 10.0, RgbaColor::new(255, 255, 255, 0.045));
        draw_trash(canvas, RectF::new(del_c.x - 5.0, del_c.y - 5.0, 10.0, 10.0), RgbaColor::new(255, 255, 255, 0.23));

        let tm_s = TextStyle {
            family: FontFamilyKind::Sans,
            size: 10.0,
            weight: 500,
            color: RgbaColor::new(255, 255, 255, 0.40),
            align: TextAlign::Right,
            valign: VAlign::Center,
            tabular_nums: true,
            tracking_em: 0.0,
            no_wrap: true,
        };
        canvas.draw_text(RectF::new(del_c.x - 52.0, cin.y + 2.0, 36.0, 16.0), &item.time_label, tm_s);

        let title_s = TextStyle {
            family: FontFamilyKind::Sans,
            size: 12.0,
            weight: 600,
            color: RgbaColor::WHITE,
            align: TextAlign::Left,
            valign: VAlign::Center,
            tabular_nums: false,
            tracking_em: 0.0,
            no_wrap: true,
        };
        let max_tw = (del_c.x - 58.0 - tx).max(60.0);
        let tw = canvas.measure_text(&item.title, title_s, max_tw).width.min(max_tw);
        canvas.draw_text_ellipsis(RectF::new(tx, cin.y, max_tw, 17.0), &item.title, title_s);
        if !item.read {
            canvas.fill_circle(PointF::new(tx + tw + 9.0, cin.y + 8.5), 3.0, RgbaColor::rgb(59, 130, 246));
        }

        let body_s = TextStyle {
            family: FontFamilyKind::Sans,
            size: 11.0,
            weight: 400,
            color: RgbaColor::new(255, 255, 255, 0.65),
            align: TextAlign::Left,
            valign: VAlign::Top,
            tabular_nums: false,
            tracking_em: 0.0,
            no_wrap: false,
        };
        canvas.draw_text(
            RectF::new(tx, cin.y + 20.0, cin.right() - tx, 28.0),
            &item.body,
            body_s,
        );

        cy += card_h + 6.0;
    }
    canvas.pop_clip();

    // 2b. Right Sidebar (`w=195px`, `gap-2.5 = 10px`)
    let sx = inner.right() - side_w;

    // Card 1: Do Not Disturb (`h = 58px`)
    let dnd_r = RectF::new(sx, body_y, side_w, 58.0);
    canvas.fill_rounded_rect(dnd_r, 16.0, RgbaColor::new(255, 255, 255, 0.05));
    canvas.stroke_rounded_rect(dnd_r.inset(0.5, 0.5), 15.5, RgbaColor::new(255, 255, 255, 0.10), 1.0);
    let dcy = dnd_r.center_y();
    let mc = PointF::new(dnd_r.x + 13.0 + 16.0, dcy);
    canvas.fill_circle(mc, 16.0, RgbaColor::new(168, 85, 247, 0.20));
    canvas.stroke_circle(mc, 15.5, RgbaColor::new(168, 85, 247, 0.30), 1.0);
    draw_moon_icon(canvas, RectF::new(mc.x - 7.5, mc.y - 7.5, 15.0, 15.0), RgbaColor::rgb(192, 132, 252));

    let dnd_t = TextStyle {
        family: FontFamilyKind::Sans,
        size: 11.5,
        weight: 600,
        color: RgbaColor::WHITE,
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.0,
        no_wrap: true,
    };
    canvas.draw_text_ellipsis(RectF::new(dnd_r.x + 54.0, dcy - 14.0, 88.0, 14.0), "Do Not Disturb", dnd_t);
    let dnd_sub = TextStyle {
        family: FontFamilyKind::Sans,
        size: 9.5,
        weight: 400,
        color: RgbaColor::new(255, 255, 255, 0.45),
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: true,
        tracking_em: 0.0,
        no_wrap: true,
    };
    let sub_txt = if state.dnd_active { "Active" } else { "22:00 – 06:00" };
    canvas.draw_text(RectF::new(dnd_r.x + 54.0, dcy + 1.0, 88.0, 13.0), sub_txt, dnd_sub);

    // iOS Switch (`w-9 h-5 = 36x20`)
    let sw_r = RectF::new(dnd_r.right() - 13.0 - 36.0, dcy - 10.0, 36.0, 20.0);
    canvas.fill_rounded_rect(
        sw_r,
        10.0,
        if state.dnd_active { RgbaColor::rgb(147, 51, 234) } else { RgbaColor::new(255, 255, 255, 0.20) },
    );
    let kx = if state.dnd_active { sw_r.right() - 10.0 } else { sw_r.x + 10.0 };
    canvas.fill_circle(PointF::new(kx, sw_r.center_y()), 8.0, RgbaColor::WHITE);

    // Card 2: PER APP (`flex-1`)
    let app_r = RectF::new(sx, dnd_r.bottom() + 10.0, side_w, (body_y + body_h - (dnd_r.bottom() + 10.0)).max(60.0));
    canvas.fill_rounded_rect(app_r, 16.0, RgbaColor::new(255, 255, 255, 0.05));
    canvas.stroke_rounded_rect(app_r.inset(0.5, 0.5), 15.5, RgbaColor::new(255, 255, 255, 0.10), 1.0);
    let ain = app_r.inset(13.0, 12.0);
    let hdr_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 10.0,
        weight: 700,
        color: RgbaColor::new(255, 255, 255, 0.40),
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.06,
        no_wrap: true,
    };
    canvas.draw_text(RectF::new(ain.x, ain.y, ain.w, 14.0), "PER APP", hdr_s);

    let mut ay = ain.y + 24.0;
    for app in &state.per_app {
        if ay + 28.0 > ain.bottom() + 2.0 {
            break;
        }
        let rr = RectF::new(ain.x, ay, ain.w, 28.0);
        let rcy = rr.center_y();
        draw_app_badge(
            canvas,
            RectF::new(rr.x + 8.0, rcy - 10.0, 20.0, 20.0),
            6.0,
            app.badge_bg,
            app.badge_fg,
            app.logo.as_ref(),
            13.0,
        );
        let ns = TextStyle {
            family: FontFamilyKind::Sans,
            size: 11.0,
            weight: 400,
            color: RgbaColor::new(255, 255, 255, 0.80),
            align: TextAlign::Left,
            valign: VAlign::Center,
            tabular_nums: false,
            tracking_em: 0.0,
            no_wrap: true,
        };
        canvas.draw_text_ellipsis(RectF::new(rr.x + 36.0, rr.y, rr.w - 86.0, 28.0), &app.app_name, ns);

        let cs = TextStyle {
            family: FontFamilyKind::Mono,
            size: 10.5,
            weight: 400,
            color: RgbaColor::new(255, 255, 255, 0.50),
            align: TextAlign::Right,
            valign: VAlign::Center,
            tabular_nums: true,
            tracking_em: 0.0,
            no_wrap: true,
        };
        canvas.draw_text(RectF::new(rr.right() - 48.0, rr.y, 18.0, 28.0), &app.count.to_string(), cs);
        draw_bell_icon(canvas, RectF::new(rr.right() - 22.5, rcy - 5.5, 11.0, 11.0), RgbaColor::new(255, 255, 255, 0.40), 1.2);
        ay += 32.0;
    }
}
