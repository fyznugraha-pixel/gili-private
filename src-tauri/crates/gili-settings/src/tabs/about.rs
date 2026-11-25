use crate::assets::{discord_logo_bitmap, draw_rounded_image, gili_logo_bitmap};
use crate::controls::{paint_card, text_style, SettingsPalette};
use crate::icons::{draw_ui_icon, UiIcon};
use crate::model::{HitAction, Language, SettingsHitMap, SettingsWindowState};
use gili_core::color::RgbaColor;
use gili_native_gfx::canvas::GfxCanvas;
use gili_native_gfx::geometry::{RectF, TextAlign, VAlign};

struct HighlightSpec {
    icon: UiIcon,
    title_id: &'static str,
    title_en: &'static str,
    desc_id: &'static str,
    desc_en: &'static str,
    badge: &'static str,
}

const LATEST_HIGHLIGHTS: [HighlightSpec; 4] = [
    HighlightSpec {
        icon: UiIcon::Cpu,
        title_id: "Optimasi CPU WebView2 & Hemat Daya Mode StandBy",
        title_en: "StandBy Mode WebView2 CPU & Overnight Power Optimization",
        desc_id: "Memperbaiki lonjakan pemakaian CPU WebView2 (~25%) dan kenaikan suhu saat mode StandBy aktif atau idle semalaman dengan mengganti loop rAF 60-144Hz dan drop-shadow SVG Jam Analog menjadi dial statis ter-memoisasi, melepas WS_EX_LAYERED setelah animasi masuk selesai, menghapus filter CSS layar penuh saat layar diredupkan, memanggang blur backdrop Media sekali per lagu, serta menjeda poller latar belakang Taskbar dan Notch saat Deep Eco aktif.",
        desc_en: "Fixes sustained WebView2 CPU spikes (~25%) and heat buildup while StandBy mode runs idle overnight by replacing the 60-144Hz Analog Clock rAF loop and SVG drop-shadow with a memoized static dial and 1Hz hand, clearing WS_EX_LAYERED after fade-in completes, removing fullscreen dim CSS filters, pre-blurring Media backdrops once per track, and pausing background Taskbar and Notch pollers during Deep Eco.",
        badge: "fix",
    },
    HighlightSpec {
        icon: UiIcon::AppWindow,
        title_id: "Klik Kanan Desktop Native & Tutup Otomatis Klik Luar (Taskbar & Mode Edit Widget)",
        title_en: "Native Desktop Right-Click Pass-Through & Outside-Click Dismiss (Taskbar & Widget Edit Mode)",
        desc_id: "Memulihkan menu klik kanan native desktop Windows (Refresh, View, Sort by, dll.) dengan membatasi region HWND Direct2D widget secara ketat ke area widget, serta membuat klik di luar otomatis menutup Start Menu, Search, Notifikasi, Quick Settings, popover Taskbar, dan Mode Edit (Jiggle) Widget.",
        desc_en: "Restores the native Windows desktop right-click menu (Refresh, View, Sort by, etc.) by scoping the Direct2D widget HWND region strictly to active widget bounds, and makes clicking outside reliably dismiss Start Menu, Search, Notifications, Quick Settings, Taskbar popovers, and Widget Edit (Jiggle) Mode.",
        badge: "fix",
    },
    HighlightSpec {
        icon: UiIcon::Activity,
        title_id: "Audio Visualizer Taskbar Realtime via WASAPI Loopback",
        title_en: "Realtime Taskbar Audio Visualizer via WASAPI Loopback",
        desc_id: "Menggerakkan modul Audio Visualizer di Gili Taskbar dengan spektrum FFT realtime dari WASAPI loopback sehingga batang equalizer langsung merespons audio sistem yang sedang diputar.",
        desc_en: "Drives the Gili Taskbar Audio Visualizer module with realtime WASAPI loopback FFT spectrum bands so equalizer bars react live to active system audio.",
        badge: "improve",
    },
    HighlightSpec {
        icon: UiIcon::LayoutDashboard,
        title_id: "Perbaikan Skala Teks Windows & Batas Widget Frameless",
        title_en: "Windows Text-Scale Clipping Fix & Tighter Frameless Widget Bounds",
        desc_id: "Memperbaiki teks yang terpotong ketika pengaturan Windows Text Scale diperbesar serta merapikan batas tampilan widget desktop mode frameless agar tetap proporsional di berbagai DPI.",
        desc_en: "Fixes clipped text under elevated Windows Text Scale settings and tightens frameless desktop widget bounds for clean proportions across DPI configurations.",
        badge: "fix",
    },
];

const VERSIONS: [(&str, &str, &str); 22] = [
    ("5.2.1", "22 Nov 2026", "about:ver:5.2.1"),
    ("5.2.0", "21 Nov 2026", "about:ver:5.2.0"),
    ("5.1.2", "19 Nov 2026", "about:ver:5.1.2"),
    ("5.1.1", "18 Nov 2026", "about:ver:5.1.1"),
    ("5.1.0", "17 Nov 2026", "about:ver:5.1.0"),
    ("5.0.0", "14 Nov 2026", "about:ver:5.0.0"),
    ("4.6.2", "14 Nov 2026", "about:ver:4.6.2"),
    ("4.6.1", "12 Nov 2026", "about:ver:4.6.1"),
    ("4.6.0", "12 Nov 2026", "about:ver:4.6.0"),
    ("4.5.2", "8 Nov 2026", "about:ver:4.5.2"),
    ("4.5.1", "7 Nov 2026", "about:ver:4.5.1"),
    ("4.4.6", "6 Nov 2026", "about:ver:4.4.6"),
    ("4.4.5", "4 Nov 2026", "about:ver:4.4.5"),
    ("4.4.4", "4 Nov 2026", "about:ver:4.4.4"),
    ("4.4.3", "3 Nov 2026", "about:ver:4.4.3"),
    ("4.4.2", "3 Nov 2026", "about:ver:4.4.2"),
    ("4.4.1", "3 Nov 2026", "about:ver:4.4.1"),
    ("4.4.0", "3 Nov 2026", "about:ver:4.4.0"),
    ("4.3.2", "1 Nov 2026", "about:ver:4.3.2"),
    ("4.3.0", "31 Okt 2026", "about:ver:4.3.0"),
    ("4.2.5", "30 Okt 2026", "about:ver:4.2.5"),
    ("4.2.4", "30 Okt 2026", "about:ver:4.2.4"),
];

pub fn paint_about_tab(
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

    // 1. App Identity Card
    let id_h = 200.0;
    paint_card(canvas, RectF::new(x, cy, w, id_h), pal);

    let px = x + 20.0;
    let pw = w - 40.0;
    let logo_r = RectF::new(px, cy + 20.0, 64.0, 64.0);
    if let Some(logo) = gili_logo_bitmap() {
        draw_rounded_image(canvas, logo_r, 18.0, logo, 1.0);
    }

    let tx = logo_r.right() + 20.0;
    let tw = (pw - 84.0).max(100.0);
    canvas.draw_text(RectF::new(tx, cy + 20.0, 120.0, 26.0), "Gili Island", text_style(22.0, 700, pal.text_primary));
    let ver_lbl = format!("v{}", state.app_version);
    let ver_r = RectF::new(tx + 114.0, cy + 24.0, 52.0, 20.0);
    canvas.fill_rounded_rect(ver_r, 10.0, pal.control_bg);
    let mut vst = text_style(11.5, 600, pal.text_secondary);
    vst.align = TextAlign::Center;
    canvas.draw_text(ver_r, &ver_lbl, vst);

    let tagline = if is_id {
        "Notch bar cerdas untuk Windows. Menghadirkan widget media, to-do list, catatan cepat, timer, dan berbagai utilitas dalam satu tempat elegan."
    } else {
        "A smart notch bar for Windows. Media controls, to-dos, quick notes, timers, and essential utilities in one elegant surface."
    };
    let mut tst = text_style(12.0, 400, pal.text_secondary);
    tst.no_wrap = false;
    tst.valign = VAlign::Top;
    canvas.draw_text(RectF::new(tx, cy + 48.0, tw, 36.0), tagline, tst);

    let credit_lbl = if is_id { "Dibuat oleh  Faiz Nugraha (@faizngraha) ↗" } else { "Made by  Faiz Nugraha (@faizngraha) ↗" };
    let author_r = RectF::new(tx, cy + 92.0, 270.0, 18.0);
    canvas.draw_text(
        author_r,
        credit_lbl,
        text_style(11.5, 600, if pal.is_light { RgbaColor::rgb(10, 132, 255) } else { RgbaColor::rgb(141, 184, 255) }),
    );
    hits.push(author_r, HitAction::ContentAction("about:instagram"), true);

    // Discord footer inside Identity card
    let div_y = cy + 132.0;
    canvas.fill_rect(RectF::new(px, div_y, pw, 1.0), pal.border);

    let dc_tile = RectF::new(px, div_y + 14.0, 36.0, 36.0);
    canvas.fill_rounded_rect(dc_tile, 10.0, RgbaColor::new(88, 101, 242, 0.16));
    canvas.stroke_rounded_rect(dc_tile, 10.0, RgbaColor::new(88, 101, 242, 0.28), 1.0);
    if let Some(dc) = discord_logo_bitmap() {
        draw_rounded_image(canvas, dc_tile.inset(8.0, 8.0), 4.0, dc, 1.0);
    }

    canvas.draw_text(
        RectF::new(dc_tile.right() + 12.0, div_y + 13.0, pw - 190.0, 16.0),
        if is_id { "Komunitas Discord Gili" } else { "Gili Discord Community" },
        text_style(12.5, 600, pal.text_primary),
    );
    canvas.draw_text_ellipsis(
        RectF::new(dc_tile.right() + 12.0, div_y + 31.0, pw - 190.0, 15.0),
        if is_id { "Yuk gabung buat diskusi, request fitur, laporan bug, & info update." } else { "Join to share feedback, request features, report bugs, and catch updates." },
        text_style(11.0, 400, pal.text_secondary),
    );

    let join_w = 122.0;
    let join_r = RectF::new(px + pw - join_w, div_y + 16.0, join_w, 32.0);
    canvas.fill_rounded_rect(join_r, 10.0, RgbaColor::rgb(88, 101, 242));
    draw_ui_icon(canvas, UiIcon::ExternalLink, RectF::new(join_r.right() - 21.0, join_r.center_y() - 5.5, 11.0, 11.0), RgbaColor::WHITE, 2.0);
    canvas.draw_text(
        RectF::new(join_r.x + 12.0, join_r.y, join_w - 34.0, 32.0),
        if is_id { "Gabung Discord" } else { "Join Discord" },
        text_style(11.5, 600, RgbaColor::WHITE),
    );
    hits.push(join_r, HitAction::ContentAction("about:discord"), true);

    cy += id_h + 20.0;

    // 2. What's New Section
    canvas.draw_text(
        RectF::new(x + 4.0, cy, w, 18.0),
        if is_id { "Yang Baru" } else { "What's New" },
        text_style(13.0, 700, pal.text_primary),
    );
    cy += 26.0;

    for (idx, (ver, date, act)) in VERSIONS.iter().enumerate() {
        let is_expanded = state.about.expanded_versions.iter().any(|v| v == ver);
        let hdr_h = 46.0;
        if is_expanded && idx == 0 {
            let mut title_st = text_style(12.0, 600, pal.text_primary);
            title_st.no_wrap = false;
            title_st.valign = VAlign::Top;
            let mut desc_st = text_style(11.0, 400, pal.text_secondary);
            desc_st.no_wrap = false;
            desc_st.valign = VAlign::Top;
            let item_layouts: Vec<(f32, f32)> = LATEST_HIGHLIGHTS.iter().map(|h| {
                let title = if is_id { h.title_id } else { h.title_en };
                let desc = if is_id { h.desc_id } else { h.desc_en };
                let t_tm = canvas.measure_text(title, title_st, w - 136.0);
                let th = t_tm.height.max(16.0);
                let d_tm = canvas.measure_text(desc, desc_st, w - 76.0);
                let ih = (12.0 + th + 6.0 + d_tm.height + 14.0).max(58.0);
                (th, ih)
            }).collect();
            let total_items_h: f32 = item_layouts.iter().map(|&(_, ih)| ih).sum();
            let card_h = hdr_h + total_items_h;
            paint_card(canvas, RectF::new(x, cy, w, card_h), pal);

            paint_version_header(canvas, x, cy, w, ver, date, true, true, is_id, pal, hits, act);
            let mut hy = cy + hdr_h;
            for (h, &(th, ih)) in LATEST_HIGHLIGHTS.iter().zip(item_layouts.iter()) {
                canvas.fill_rect(RectF::new(x, hy, w, 1.0), pal.border);
                let ic = RectF::new(x + 16.0, hy + 13.0, 28.0, 28.0);
                canvas.fill_rounded_rect(ic, 8.0, pal.control_bg);
                draw_ui_icon(canvas, h.icon, ic.inset(7.0, 7.0), pal.text_primary, 1.9);

                let tx = ic.right() + 12.0;
                let tw = (w - 76.0).max(100.0);
                let title = if is_id { h.title_id } else { h.title_en };
                canvas.draw_text(RectF::new(tx, hy + 12.0, tw - 66.0, th + 2.0), title, title_st);

                let t_single = canvas.measure_text(title, text_style(12.0, 600, pal.text_primary), 2000.0);
                let wraps = t_single.width > (tw - 66.0);
                let bx = if wraps { x + w - 74.0 } else { (tx + t_single.width + 8.0).min(x + w - 74.0) };
                let by = if wraps { hy + 12.0 } else { hy + 12.5 };
                let (b_bg, b_fg, b_lbl, bw) = if h.badge == "fix" {
                    (RgbaColor::new(255, 159, 10, 0.16), RgbaColor::rgb(255, 159, 10), if is_id { "PERBAIKAN" } else { "FIX" }, if is_id { 68.0 } else { 32.0 })
                } else {
                    (RgbaColor::new(10, 132, 255, 0.16), RgbaColor::rgb(141, 184, 255), if is_id { "PENINGKATAN" } else { "IMPROVED" }, if is_id { 76.0 } else { 62.0 })
                };
                let bp = RectF::new(bx, by, bw, 15.0);
                canvas.fill_rounded_rect(bp, 7.5, b_bg);
                let mut bst = text_style(9.0, 700, b_fg);
                bst.align = TextAlign::Center;
                canvas.draw_text(bp, b_lbl, bst);

                canvas.draw_text(
                    RectF::new(tx, hy + 12.0 + th + 4.0, tw, ih - (16.0 + th)),
                    if is_id { h.desc_id } else { h.desc_en },
                    desc_st,
                );
                hy += ih;
            }
            cy += card_h + 8.0;
        } else if is_expanded {
            let note = if is_id {
                format!("Rilis Gili Island v{ver} ({date}) — peningkatan stabilitas, performa, dan penyempurnaan antarmuka.")
            } else {
                format!("Gili Island v{ver} release ({date}) — stability improvements, performance tuning, and UI polish.")
            };
            let mut note_st = text_style(11.5, 400, pal.text_secondary);
            note_st.no_wrap = false;
            note_st.valign = VAlign::Top;
            let nm = canvas.measure_text(&note, note_st, (w - 32.0).max(80.0));
            let body_h = (nm.height + 24.0).max(46.0);
            let card_h = hdr_h + body_h;
            paint_card(canvas, RectF::new(x, cy, w, card_h), pal);
            paint_version_header(canvas, x, cy, w, ver, date, false, true, is_id, pal, hits, act);
            canvas.fill_rect(RectF::new(x, cy + hdr_h, w, 1.0), pal.border);
            canvas.draw_text(RectF::new(x + 16.0, cy + hdr_h + 12.0, (w - 32.0).max(80.0), body_h - 16.0), &note, note_st);
            cy += card_h + 8.0;
        } else {
            paint_card(canvas, RectF::new(x, cy, w, hdr_h), pal);
            paint_version_header(canvas, x, cy, w, ver, date, idx == 0, false, is_id, pal, hits, act);
            cy += hdr_h + 8.0;
        }
    }

    // 3. Footer Note Card
    let ft_h = 50.0;
    paint_card(canvas, RectF::new(x, cy, w, ft_h), pal);
    let mut fst = text_style(12.0, 500, pal.text_secondary);
    fst.align = TextAlign::Center;
    canvas.draw_text(
        RectF::new(x, cy, w, ft_h),
        if is_id { "Terima kasih sudah menggunakan Gili" } else { "Thank you for using Gili" },
        fst,
    );
    cy += ft_h + 12.0;

    cy - start_y
}

#[allow(clippy::too_many_arguments)]
fn paint_version_header(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    w: f32,
    ver: &str,
    date: &str,
    is_latest: bool,
    expanded: bool,
    is_id: bool,
    pal: &SettingsPalette,
    hits: &mut SettingsHitMap,
    action_id: &'static str,
) {
    let hdr = RectF::new(x, y, w, 46.0);
    let mut cx = x + 16.0;
    let ver_str = format!("v{ver}");
    canvas.draw_text(RectF::new(cx, y, 56.0, 46.0), &ver_str, text_style(14.0, 700, pal.text_primary));
    cx += 54.0;
    if is_latest {
        let lp = RectF::new(cx, y + 14.0, 56.0, 18.0);
        canvas.fill_rounded_rect(lp, 9.0, pal.active_blue);
        let mut lst = text_style(9.5, 700, RgbaColor::WHITE);
        lst.align = TextAlign::Center;
        canvas.draw_text(lp, if is_id { "TERBARU" } else { "LATEST" }, lst);
        cx += 64.0;
    }
    canvas.draw_text(RectF::new(cx, y, 120.0, 46.0), date, text_style(11.5, 400, pal.text_muted));
    draw_ui_icon(
        canvas,
        if expanded { UiIcon::ChevronUp } else { UiIcon::ChevronDown },
        RectF::new(x + w - 30.0, y + 16.0, 14.0, 14.0),
        pal.text_muted,
        2.0,
    );
    hits.push(hdr, HitAction::ContentAction(action_id), true);
}
