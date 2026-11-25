use crate::controls::{
    paint_card, paint_pill_button, paint_setting_row, row_height_for_text, text_style,
    SettingsPalette,
};
use crate::icons::{draw_ui_icon, UiIcon};
use crate::model::{HitAction, Language, SettingsHitMap, SettingsWindowState};
use gili_core::color::RgbaColor;
use gili_native_gfx::canvas::GfxCanvas;
use gili_native_gfx::geometry::{RectF, TextAlign};

pub fn paint_system_tab(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    w: f32,
    state: &SettingsWindowState,
    pal: &SettingsPalette,
    hits: &mut SettingsHitMap,
) -> f32 {
    let is_id = state.language == Language::Id;
    let inner_w = w - 24.0;

    let upd_sub = match state.system.update_status.as_str() {
        "checking" => if is_id { "Memeriksa pembaruan..." } else { "Checking for updates..." }.to_string(),
        "available" => format!(
            "{}: v{}",
            if is_id { "Pembaruan tersedia" } else { "Update available" },
            state.update_version.as_deref().unwrap_or(&state.app_version)
        ),
        _ => {
            if is_id {
                format!("Versi {}, sudah yang terbaru", state.app_version)
            } else {
                format!("Version {}, up to date", state.app_version)
            }
        }
    };
    let upd_btn = if state.system.update_status == "available" {
        if is_id { "Perbarui Sekarang" } else { "Update Now" }
    } else if is_id {
        "Periksa Pembaruan"
    } else {
        "Check for Updates"
    };
    let clean_sub = if is_id {
        "Hapus file sementara dan cache Windows"
    } else {
        "Delete temporary files and Windows cache"
    };
    let clean_btn = if is_id { "Bersihkan" } else { "Clean" };
    let test_sub = if is_id { "Tutup notch lalu tampilkan pop-up uji" } else { "Close notch and show test pop-up" };
    let test_btn = if is_id { "Uji pop-up" } else { "Test Pop-up" };
    let reset_sub = if is_id { "Kembali ke bawaan, tidak bisa dibatalkan" } else { "Restore to defaults, cannot be undone" };
    let reset_btn = if state.system.confirm_reset {
        if is_id { "Yakin Reset?" } else { "Confirm Reset?" }
    } else if is_id {
        "Atur ulang"
    } else {
        "Reset"
    };

    let measure_btn_w = |lbl: &str, extra: f32| -> f32 {
        canvas.measure_text(lbl, text_style(12.0, 500, RgbaColor::WHITE), 220.0).width.ceil() + 28.0 + extra
    };

    let r1_w = measure_btn_w(upd_btn, 0.0);
    let r2_w = measure_btn_w(clean_btn, 18.0);
    let r3_w = measure_btn_w(test_btn, 0.0);
    let r4_w = measure_btn_w(reset_btn, 0.0);

    let r1_h = row_height_for_text(canvas, inner_w, Some(&upd_sub), r1_w);
    let r2_h = row_height_for_text(canvas, inner_w, Some(clean_sub), r2_w);
    let r3_h = row_height_for_text(canvas, inner_w, Some(test_sub), r3_w);
    let r4_h = row_height_for_text(canvas, inner_w, Some(reset_sub), r4_w);

    let card_h = 24.0 + r1_h + 2.0 + r2_h + 2.0 + r3_h + 2.0 + r4_h;
    paint_card(canvas, RectF::new(x, y, w, card_h), pal);

    let ix = x + 12.0;
    let mut iy = y + 12.0;

    iy += paint_setting_row(
        canvas, ix, iy, inner_w,
        UiIcon::RefreshCw,
        if pal.is_light { RgbaColor::new(50, 173, 230, 0.15) } else { RgbaColor::rgb(19, 38, 45) },
        if pal.is_light { RgbaColor::rgb(2, 132, 199) } else { RgbaColor::rgb(100, 210, 255) },
        if is_id { "Pembaruan perangkat lunak" } else { "Software Update" },
        Some(&upd_sub),
        r1_w, pal,
        |c, rx, mcy| {
            let b = paint_pill_button(c, rx, mcy, upd_btn, pal.control_bg, pal.text_primary, None);
            hits.push(b, HitAction::ContentAction("check_update"), true);
        },
    ) + 2.0;

    iy += paint_setting_row(
        canvas, ix, iy, inner_w,
        UiIcon::Trash2,
        if pal.is_light { RgbaColor::new(245, 158, 11, 0.15) } else { RgbaColor::rgb(43, 36, 19) },
        if pal.is_light { RgbaColor::rgb(180, 83, 9) } else { RgbaColor::rgb(255, 214, 10) },
        if is_id { "Bersihkan file sementara" } else { "Clean Temporary Files" },
        Some(clean_sub),
        r2_w, pal,
        |c, rx, mcy| {
            let (bg, fg, bd) = if pal.is_light {
                (RgbaColor::new(245, 158, 11, 0.12), RgbaColor::rgb(146, 64, 14), RgbaColor::new(245, 158, 11, 0.25))
            } else {
                (RgbaColor::new(255, 214, 10, 0.10), RgbaColor::rgb(255, 214, 10), RgbaColor::new(255, 214, 10, 0.20))
            };
            let lbl_w = c.measure_text(clean_btn, text_style(12.0, 500, fg), 180.0).width.ceil();
            let bw = lbl_w + 46.0;
            let b = RectF::new(rx - bw, mcy - 15.0, bw, 30.0);
            c.fill_rounded_rect(b, 15.0, bg);
            c.stroke_rounded_rect(b, 15.0, bd, 1.0);
            draw_ui_icon(c, UiIcon::Trash2, RectF::new(b.x + 14.0, b.center_y() - 6.5, 13.0, 13.0), fg, 2.0);
            let mut tst = text_style(12.0, 500, fg);
            tst.align = TextAlign::Left;
            c.draw_text(RectF::new(b.x + 33.0, b.y, lbl_w + 4.0, b.h), clean_btn, tst);
            hits.push(b, HitAction::ContentAction("clear_temp"), true);
        },
    ) + 2.0;

    iy += paint_setting_row(
        canvas, ix, iy, inner_w,
        UiIcon::Send,
        if pal.is_light { RgbaColor::new(191, 90, 242, 0.12) } else { RgbaColor::rgb(36, 28, 48) },
        RgbaColor::rgb(191, 90, 242),
        if is_id { "Uji notifikasi idle" } else { "Test Idle Notification" },
        Some(test_sub),
        r3_w, pal,
        |c, rx, mcy| {
            let b = paint_pill_button(c, rx, mcy, test_btn, pal.control_bg, pal.text_primary, None);
            hits.push(b, HitAction::ContentAction("test_notif"), true);
        },
    ) + 2.0;

    paint_setting_row(
        canvas, ix, iy, inner_w,
        UiIcon::AlertTriangle,
        if pal.is_light { RgbaColor::new(255, 69, 58, 0.12) } else { RgbaColor::rgb(51, 22, 22) },
        RgbaColor::rgb(255, 69, 58),
        if is_id { "Atur ulang semua pengaturan" } else { "Reset All Settings" },
        Some(reset_sub),
        r4_w, pal,
        |c, rx, mcy| {
            let b = paint_pill_button(
                c, rx, mcy, reset_btn,
                RgbaColor::new(255, 69, 58, 0.15),
                RgbaColor::rgb(255, 69, 58),
                Some(RgbaColor::new(255, 69, 58, 0.25)),
            );
            hits.push(b, HitAction::ContentAction("reset_all"), true);
        },
    );

    card_h
}
