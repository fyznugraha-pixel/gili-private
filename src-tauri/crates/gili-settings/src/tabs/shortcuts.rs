use crate::controls::{paint_card, paint_ios_switch, text_style, SettingsPalette};
use crate::icons::{draw_ui_icon, UiIcon};
use crate::model::{HitAction, Language, SettingsHitMap, SettingsWindowState};
use gili_core::color::RgbaColor;
use gili_native_gfx::canvas::GfxCanvas;
use gili_native_gfx::geometry::{FontFamilyKind, RectF, TextAlign};

fn shortcut_meta(id: &str, is_id: bool) -> (UiIcon, RgbaColor, RgbaColor, &'static str, &'static str) {
    match id {
        "toggle_notch" => (
            UiIcon::Layers, RgbaColor::rgb(20, 35, 51), RgbaColor::rgb(56, 130, 246),
            if is_id { "Buka / Tutup Notch" } else { "Open / Close Notch" },
            if is_id { "Buka atau tutup panel dynamic island" } else { "Toggle the dynamic island panel" },
        ),
        "quick_task" => (
            UiIcon::PlusCircle, RgbaColor::rgb(19, 44, 30), RgbaColor::rgb(52, 199, 89),
            if is_id { "Tambah Tugas Cepat" } else { "Quick Add Task" },
            if is_id { "Buka catatan tugas cepat tanpa gangguan" } else { "Open quick task note without interrupting" },
        ),
        "quick_note" => (
            UiIcon::StickyNote, RgbaColor::rgb(42, 36, 18), RgbaColor::rgb(245, 158, 11),
            if is_id { "Catatan Cepat" } else { "Quick Note" },
            if is_id { "Buka catatan cepat langsung dari notch" } else { "Open quick note directly from notch" },
        ),
        "open_media" => (
            UiIcon::Music, RgbaColor::rgb(44, 24, 46), RgbaColor::rgb(217, 70, 239),
            if is_id { "Buka Halaman Musik" } else { "Open Music Page" },
            if is_id { "Buka langsung panel Now Playing" } else { "Jump straight to the Now Playing panel" },
        ),
        "toggle_media_playback" => (
            UiIcon::Play, RgbaColor::rgb(44, 32, 16), RgbaColor::rgb(255, 159, 10),
            if is_id { "Play / Pause Musik" } else { "Play / Pause Music" },
            if is_id { "Jeda atau putar musik di latar belakang" } else { "Toggle audio playback in background" },
        ),
        "toggle_focus_mode" => (
            UiIcon::Moon, RgbaColor::rgb(31, 26, 58), RgbaColor::rgb(129, 140, 248),
            if is_id { "Nyalakan / Matikan Mode Fokus" } else { "Toggle Focus Mode" },
            if is_id { "Beralih antara Normal dan Jangan Ganggu" } else { "Switch between Normal and Do Not Disturb" },
        ),
        "toggle_hide" => (
            UiIcon::EyeOff, RgbaColor::rgb(30, 30, 36), RgbaColor::rgb(156, 163, 175),
            if is_id { "Sembunyikan / Tampilkan Notch" } else { "Hide / Show Notch" },
            if is_id { "Sembunyikan pill notch sepenuhnya" } else { "Completely hide the notch pill" },
        ),
        "switch_monitor" => (
            UiIcon::Monitor, RgbaColor::rgb(20, 35, 51), RgbaColor::rgb(56, 130, 246),
            if is_id { "Pindah Layar Monitor" } else { "Switch Display Monitor" },
            if is_id { "Scan layar dan pindahkan notch ke monitor berikutnya" } else { "Scan displays and cycle notch to the next monitor" },
        ),
        "toggle_miniplayer" => (
            UiIcon::PictureInPicture, RgbaColor::rgb(26, 35, 51), RgbaColor::rgb(56, 189, 248),
            if is_id { "Buka / Tutup Mini Player" } else { "Toggle Mini Player" },
            if is_id { "Buka atau sembunyikan mini player lirik mengambang" } else { "Open or close floating lyrics mini player" },
        ),
        "open_ai_chat" => (
            UiIcon::MessageCircle, RgbaColor::rgb(20, 35, 51), RgbaColor::rgb(56, 130, 246),
            "Quick AI Chat",
            if is_id { "Buka kartu tanya AI cepat di notch" } else { "Open quick AI prompt card in notch" },
        ),
        "toggle_standby" => (
            UiIcon::Monitor, RgbaColor::rgb(44, 34, 16), RgbaColor::rgb(255, 159, 10),
            if is_id { "Buka / Tutup StandBy" } else { "Toggle StandBy" },
            if is_id { "Buka atau tutup tampilan jam meja StandBy" } else { "Open or destroy fullscreen StandBy desk display" },
        ),
        _ => (
            UiIcon::LayoutDashboard, RgbaColor::rgb(16, 43, 36), RgbaColor::rgb(52, 195, 160),
            if is_id { "Buka / Tutup Papan Widget" } else { "Toggle Widget Board" },
            if is_id { "Tampilkan atau sembunyikan overlay Papan Widget Desktop" } else { "Show or hide desktop widget board overlay" },
        ),
    }
}

fn format_chips(acc: &str) -> Vec<&'static str> {
    acc.split('+')
        .map(|part| match part {
            "Control" => "Ctrl",
            "Alt" => "Alt",
            "Shift" => "Shift",
            "G" => "G",
            "T" => "T",
            "N" => "N",
            "D" => "D",
            "M" => "M",
            "A" => "A",
            "S" => "S",
            "W" => "W",
            _ => "Key",
        })
        .collect()
}

pub fn paint_shortcuts_tab(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    w: f32,
    state: &SettingsWindowState,
    pal: &SettingsPalette,
    hits: &mut SettingsHitMap,
) -> f32 {
    let is_id = state.language == Language::Id;
    let sc = &state.shortcuts;
    let row_h = 53.0;
    let row_gap = 6.0;
    let header_h = 41.0;
    let n = sc.entries.len() as f32;
    let card_h = 32.0 + header_h + 14.0 + n * row_h + (n - 1.0).max(0.0) * row_gap;
    paint_card(canvas, RectF::new(x, y, w, card_h), pal);

    let ix = x + 16.0;
    let iw = w - 32.0;
    let mut cy = y + 16.0;

    // Master Header
    let icon_c = RectF::new(ix + 4.0, cy, 32.0, 32.0);
    canvas.fill_circle(
        gili_native_gfx::geometry::PointF::new(icon_c.center_x(), icon_c.center_y()),
        16.0,
        if pal.is_light { RgbaColor::new(0, 122, 255, 0.15) } else { RgbaColor::rgb(20, 35, 51) },
    );
    draw_ui_icon(
        canvas,
        UiIcon::Keyboard,
        icon_c.inset(7.0, 7.0),
        if pal.is_light { RgbaColor::rgb(0, 122, 255) } else { RgbaColor::rgb(56, 130, 246) },
        2.0,
    );

    canvas.draw_text(
        RectF::new(icon_c.right() + 10.0, cy, 240.0, 17.0),
        if is_id { "Pintasan Keyboard" } else { "Keyboard Shortcuts" },
        text_style(13.0, 600, pal.text_primary),
    );
    canvas.draw_text(
        RectF::new(icon_c.right() + 10.0, cy + 17.0, 280.0, 15.0),
        if is_id { "Kendalikan Gili cepat dengan pintasan global" } else { "Quickly control Gili with global hotkeys" },
        text_style(11.0, 400, if pal.is_light { RgbaColor::rgb(115, 115, 115) } else { RgbaColor::new(255, 255, 255, 0.45) }),
    );

    let sw_rect = RectF::new(ix + iw - 48.0 - 4.0, cy + 2.0, 48.0, 28.0);
    paint_ios_switch(canvas, sw_rect, sc.enabled, true, false);
    hits.push(sw_rect, HitAction::ContentAction("toggle_shortcuts_enabled"), true);

    let enable_lbl = if is_id { "Aktifkan pintasan global" } else { "Enable global shortcuts" };
    let mut est = text_style(11.0, 400, if pal.is_light { RgbaColor::rgb(115, 115, 115) } else { RgbaColor::new(255, 255, 255, 0.50) });
    est.align = TextAlign::Right;
    canvas.draw_text(RectF::new(sw_rect.x - 168.0, cy + 2.0, 160.0, 28.0), enable_lbl, est);

    canvas.fill_rect(RectF::new(ix, cy + header_h, iw, 1.0), pal.border);
    cy += header_h + 14.0;

    let change_lbl = if is_id { "Ubah" } else { "Change" };
    let empty_lbl = if is_id { "Belum diatur" } else { "Not assigned" };

    for (idx, entry) in sc.entries.iter().enumerate() {
        let (icon, bg, fg, title, desc) = shortcut_meta(&entry.id, is_id);
        let row = RectF::new(ix, cy, iw, row_h);
        let row_bg = if pal.is_light { RgbaColor::new(0, 0, 0, 0.02) } else { RgbaColor::new(255, 255, 255, 0.02) };
        let row_bd = if pal.is_light { RgbaColor::new(0, 0, 0, 0.04) } else { RgbaColor::new(255, 255, 255, 0.04) };
        canvas.fill_rounded_rect(row, 12.0, row_bg);
        canvas.stroke_rounded_rect(row, 12.0, row_bd, 1.0);

        let ib = RectF::new(row.x + 10.0, row.center_y() - 14.0, 28.0, 28.0);
        canvas.fill_rounded_rect(ib, 8.0, bg);
        draw_ui_icon(canvas, icon, ib.inset(5.5, 5.5), fg, 2.0);

        let is_rec = sc.recording_id.as_deref() == Some(entry.id.as_str());
        let btn_lbl = if is_rec {
            if is_id { "Batal" } else { "Cancel" }
        } else {
            change_lbl
        };
        let change_w = canvas.measure_text(btn_lbl, text_style(11.0, 500, RgbaColor::WHITE), 120.0).width.ceil() + 16.0;
        let chg_rect = RectF::new(row.right() - 10.0 - change_w, row.center_y() - 12.0, change_w, 24.0);
        canvas.fill_rounded_rect(
            chg_rect,
            8.0,
            if is_rec {
                RgbaColor::new(56, 130, 246, 0.22)
            } else if pal.is_light {
                RgbaColor::new(0, 0, 0, 0.06)
            } else {
                RgbaColor::new(255, 255, 255, 0.07)
            },
        );
        let mut cst = text_style(11.0, 500, if is_rec { RgbaColor::rgb(56, 130, 246) } else if pal.is_light { RgbaColor::rgb(29, 29, 31) } else { RgbaColor::new(255, 255, 255, 0.80) });
        cst.align = TextAlign::Center;
        canvas.draw_text(chg_rect, btn_lbl, cst);
        hits.push(chg_rect, HitAction::IndexedAction("sc:edit", idx), true);

        let mut rx = chg_rect.x - 6.0;
        if let Some(acc) = &entry.accelerator {
            let chips = format_chips(acc);
            let mut mono_st = text_style(11.0, 500, if pal.is_light { RgbaColor::rgb(29, 29, 31) } else { RgbaColor::new(255, 255, 255, 0.85) });
            mono_st.family = FontFamilyKind::Mono;
            mono_st.align = TextAlign::Center;
            for chip in chips.iter().rev() {
                let cw = canvas.measure_text(chip, mono_st, 80.0).width.ceil() + 12.0;
                let crect = RectF::new(rx - cw, row.center_y() - 11.0, cw, 22.0);
                let cbg = if pal.is_light { RgbaColor::new(0, 0, 0, 0.06) } else { RgbaColor::rgb(26, 26, 34) };
                let cbd = if pal.is_light { RgbaColor::new(0, 0, 0, 0.10) } else { RgbaColor::new(255, 255, 255, 0.10) };
                canvas.fill_rounded_rect(crect, 6.0, cbg);
                canvas.stroke_rounded_rect(crect, 6.0, cbd, 1.0);
                canvas.draw_text(crect, chip, mono_st);
                rx -= cw + 4.0;
            }
        } else {
            let mut em_st = text_style(11.0, 400, if pal.is_light { RgbaColor::rgb(163, 163, 163) } else { RgbaColor::new(255, 255, 255, 0.30) });
            em_st.align = TextAlign::Right;
            canvas.draw_text(RectF::new(rx - 90.0, row.y, 86.0, row.h), empty_lbl, em_st);
            rx -= 90.0;
        }

        let tx = ib.right() + 10.0;
        let tw = (rx - tx - 8.0).max(60.0);
        canvas.draw_text_ellipsis(
            RectF::new(tx, row.y + 8.0, tw, 15.0),
            title,
            text_style(12.0, 500, if pal.is_light { RgbaColor::rgb(29, 29, 31) } else { RgbaColor::new(255, 255, 255, 0.90) }),
        );
        canvas.draw_text_ellipsis(
            RectF::new(tx, row.y + 24.0, tw, 14.0),
            desc,
            text_style(10.0, 400, if pal.is_light { RgbaColor::rgb(115, 115, 115) } else { RgbaColor::new(255, 255, 255, 0.40) }),
        );

        cy += row_h + row_gap;
    }

    card_h
}
