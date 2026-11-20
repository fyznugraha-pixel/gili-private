use crate::native_d2d::{D2dCompositionSurface, LucideIcon, RectF, Rgba, TextAlign};
use crate::shelf_server::{format_file_size, get_shelf_transfer_status};

use super::{hovered, ts, ExpandedDrawContext, HitAction, HitRegion, Palette};

pub(super) fn draw_drop_shelf_tab(
    surface: &mut D2dCompositionSurface,
    ctx: &ExpandedDrawContext<'_>,
    pal: &Palette,
    area: RectF,
    hits: &mut Vec<HitRegion>,
) {
    let is_en = ctx.snap.language.eq_ignore_ascii_case("en");
    let files = &ctx.snap.shelf_files;
    let blue = Rgba::from_rgb8(56, 130, 246, 1.0);
    let session = get_shelf_transfer_status().ok().flatten();
    let top_offset = if let Some(ref sess) = session {
        draw_active_session_pill(surface, pal, RectF::new(area.x, area.y, area.w, 26.0), &sess.url, &sess.mode, is_en, hits);
        32.0
    } else {
        0.0
    };

    if files.is_empty() {
        let dz = RectF::new(area.x, area.y + top_offset, area.w, (area.h - top_offset).max(110.0));
        let dz_bg = if pal.light { pal.card_bg } else { Rgba::from_rgb8(13, 13, 18, 1.0) };
        surface.draw_rounded_rect(dz, 20.0, Some(dz_bg), Some((Rgba::WHITE.with_alpha(0.12), 1.5)));

        let cy = dz.y + (dz.h - 116.0).max(8.0) * 0.5;
        let icon_box = RectF::new(dz.x + dz.w * 0.5 - 20.0, cy, 40.0, 40.0);
        surface.draw_rounded_rect(icon_box, 12.0, Some(Rgba::WHITE.with_alpha(0.06)), Some((Rgba::WHITE.with_alpha(0.08), 1.0)));
        surface.draw_lucide_icon(LucideIcon::Upload, icon_box.inset(10.5, 10.5), Rgba::from_rgb8(212, 212, 216, 1.0), 2.0);

        surface.draw_text("Drop files here to stash", RectF::new(dz.x + 20.0, cy + 46.0, dz.w - 40.0, 20.0), &ts(14.0, true, pal.fg, TextAlign::Center, true));
        surface.draw_text(if is_en { "Drag files from Explorer or pick below to keep ready" } else { "Tarik file dari Explorer atau pilih di bawah untuk disimpan" }, RectF::new(dz.x + 30.0, cy + 68.0, dz.w - 60.0, 16.0), &ts(11.0, false, Rgba::from_rgb8(161, 161, 170, 1.0), TextAlign::Center, true));

        let choose_lbl = if is_en { "Choose files..." } else { "Pilih file..." };
        let recv_lbl = if is_en { "Receive from Phone" } else { "Terima dari HP" };
        let cw = surface.measure_text_width(choose_lbl, &ts(11.0, true, pal.fg, TextAlign::Left, false)) + 26.0;
        let rw = surface.measure_text_width(recv_lbl, &ts(11.0, true, pal.fg, TextAlign::Left, false)) + 40.0;
        let bx = dz.x + (dz.w - cw - rw - 8.0) * 0.5;
        let by = cy + 92.0;

        let choose_r = RectF::new(bx, by, cw, 28.0);
        surface.draw_rounded_rect(choose_r, 14.0, Some(if hovered(ctx, choose_r) { pal.pill_hover } else { Rgba::WHITE.with_alpha(0.04) }), Some((Rgba::WHITE.with_alpha(0.12), 1.0)));
        surface.draw_text(choose_lbl, choose_r, &ts(11.0, true, pal.fg, TextAlign::Center, false));
        hits.push(HitRegion { rect: choose_r, action: HitAction::ShelfPickFiles, is_slider: false });

        let recv_r = RectF::new(bx + cw + 8.0, by, rw, 28.0);
        surface.draw_rounded_rect(recv_r, 14.0, Some(blue.with_alpha(0.12)), Some((blue.with_alpha(0.35), 1.0)));
        surface.draw_lucide_icon(LucideIcon::Smartphone, RectF::new(recv_r.x + 11.0, recv_r.y + 8.0, 12.0, 12.0), Rgba::from_rgb8(141, 184, 255, 1.0), 2.0);
        surface.draw_text(recv_lbl, RectF::new(recv_r.x + 26.0, recv_r.y, rw - 32.0, 28.0), &ts(11.0, true, Rgba::from_rgb8(141, 184, 255, 1.0), TextAlign::Left, false));
        hits.push(HitRegion { rect: recv_r, action: HitAction::ShelfStartReceive, is_slider: false });
        return;
    }

    let ty = area.y + top_offset;
    let count_txt = if files.len() == 1 { "1 file".into() } else { format!("{} files", files.len()) };
    let cnt_w = surface.measure_text_width(&count_txt, &ts(11.0, true, pal.fg, TextAlign::Left, false)) + 20.0;
    surface.draw_rounded_rect(RectF::new(area.x, ty + 2.0, cnt_w, 22.0), 11.0, Some(Rgba::WHITE.with_alpha(0.07)), Some((Rgba::WHITE.with_alpha(0.08), 1.0)));
    surface.draw_text(&count_txt, RectF::new(area.x, ty + 2.0, cnt_w, 22.0), &ts(11.0, true, pal.fg, TextAlign::Center, false));

    let coral = Rgba::from_rgb8(251, 113, 133, 1.0);
    let clr_r = RectF::new(area.x + area.w - 64.0, ty, 64.0, 26.0);
    surface.draw_rounded_rect(clr_r, 8.0, Some(coral.with_alpha(0.12)), None);
    surface.draw_lucide_icon(LucideIcon::Trash2, RectF::new(clr_r.x + 8.0, clr_r.y + 7.0, 11.5, 11.5), coral, 2.0);
    surface.draw_text(if is_en { "Clear" } else { "Hapus" }, RectF::new(clr_r.x + 22.0, clr_r.y, 38.0, 26.0), &ts(11.0, true, coral, TextAlign::Left, false));
    hits.push(HitRegion { rect: clr_r, action: HitAction::ShelfClearAll, is_slider: false });

    let recv_r = RectF::new(clr_r.x - 78.0, ty, 72.0, 26.0);
    surface.draw_rounded_rect(recv_r, 8.0, Some(Rgba::WHITE.with_alpha(0.05)), Some((Rgba::WHITE.with_alpha(0.08), 1.0)));
    surface.draw_text(if is_en { "Receive" } else { "Terima" }, recv_r, &ts(11.0, false, pal.fg, TextAlign::Center, false));
    hits.push(HitRegion { rect: recv_r, action: HitAction::ShelfStartReceive, is_slider: false });

    let send_lbl = if is_en { "Send to Phone" } else { "Kirim ke HP" };
    let send_w = surface.measure_text_width(send_lbl, &ts(11.0, true, Rgba::WHITE, TextAlign::Left, false)) + 34.0;
    let send_r = RectF::new(recv_r.x - send_w - 6.0, ty, send_w, 26.0);
    surface.draw_rounded_rect(send_r, 8.0, Some(blue), None);
    surface.draw_lucide_icon(LucideIcon::Smartphone, RectF::new(send_r.x + 9.0, send_r.y + 7.0, 12.0, 12.0), Rgba::WHITE, 2.1);
    surface.draw_text(send_lbl, RectF::new(send_r.x + 24.0, send_r.y, send_w - 30.0, 26.0), &ts(11.0, true, Rgba::WHITE, TextAlign::Left, false));
    hits.push(HitRegion { rect: send_r, action: HitAction::ShelfStartSend, is_slider: false });

    let add_r = RectF::new(send_r.x - 62.0, ty, 56.0, 26.0);
    surface.draw_rounded_rect(add_r, 8.0, Some(Rgba::WHITE.with_alpha(0.06)), Some((Rgba::WHITE.with_alpha(0.08), 1.0)));
    surface.draw_lucide_icon(LucideIcon::Plus, RectF::new(add_r.x + 8.0, add_r.y + 7.0, 12.0, 12.0), pal.fg, 2.2);
    surface.draw_text("Add", RectF::new(add_r.x + 22.0, add_r.y, 30.0, 26.0), &ts(11.0, true, pal.fg, TextAlign::Left, false));
    hits.push(HitRegion { rect: add_r, action: HitAction::ShelfPickFiles, is_slider: false });

    let row_y = ty + 34.0;
    let max_cards = ((area.w + 10.0) / 148.0).floor().max(1.0) as usize;
    for (idx, file) in files.iter().take(max_cards).enumerate() {
        let cx = area.x + idx as f32 * 148.0;
        let preview = RectF::new(cx, row_y, 138.0, 94.0);
        surface.draw_rounded_rect(preview, 14.0, Some(Rgba::from_rgb8(18, 18, 23, 1.0)), Some((Rgba::WHITE.with_alpha(0.10), 1.0)));
        surface.draw_lucide_icon(LucideIcon::FileText, RectF::new(cx + 55.0, row_y + 33.0, 28.0, 28.0), Rgba::from_rgb8(141, 184, 255, 1.0), 1.8);

        let rm_r = RectF::new(cx + 114.0, row_y + 6.0, 18.0, 18.0);
        let open_r = RectF::new(cx + 92.0, row_y + 6.0, 18.0, 18.0);
        surface.draw_ellipse(open_r.x + 9.0, open_r.y + 9.0, 9.0, 9.0, Some(Rgba::BLACK.with_alpha(0.70)), Some((Rgba::WHITE.with_alpha(0.12), 1.0)));
        surface.draw_lucide_icon(LucideIcon::ExternalLink, open_r.inset(4.0, 4.0), Rgba::WHITE, 2.0);
        hits.push(HitRegion { rect: open_r, action: HitAction::ShelfOpenFile(file.path.clone()), is_slider: false });

        surface.draw_ellipse(rm_r.x + 9.0, rm_r.y + 9.0, 9.0, 9.0, Some(Rgba::BLACK.with_alpha(0.70)), Some((Rgba::WHITE.with_alpha(0.12), 1.0)));
        surface.draw_lucide_icon(LucideIcon::X, rm_r.inset(4.5, 4.5), Rgba::WHITE, 2.2);
        hits.push(HitRegion { rect: rm_r, action: HitAction::ShelfRemoveFile(file.id.clone()), is_slider: false });

        surface.draw_text(&file.name, RectF::new(cx + 2.0, row_y + 97.0, 134.0, 15.0), &ts(11.5, true, pal.fg, TextAlign::Left, true));
        let ext = if file.ext.trim().is_empty() { "FILE".to_string() } else { file.ext.trim_start_matches('.').to_uppercase() };
        let meta = format!("{} · {}", ext, format_file_size(file.size_bytes));
        surface.draw_text(&meta, RectF::new(cx + 2.0, row_y + 112.0, 134.0, 12.0), &ts(9.5, false, pal.sub, TextAlign::Left, true));
    }
}

fn draw_active_session_pill(
    surface: &mut D2dCompositionSurface,
    pal: &Palette,
    r: RectF,
    url: &str,
    mode: &str,
    is_en: bool,
    hits: &mut Vec<HitRegion>,
) {
    let blue = Rgba::from_rgb8(56, 130, 246, 1.0);
    surface.draw_rounded_rect(r, 10.0, Some(blue.with_alpha(0.12)), Some((blue.with_alpha(0.30), 1.0)));
    let label = format!("{} · {}", if mode == "receive" { if is_en { "Receiving" } else { "Menerima" } } else if is_en { "Sharing" } else { "Berbagi" }, url);
    surface.draw_text(&label, RectF::new(r.x + 10.0, r.y, r.w - 120.0, r.h), &ts(11.0, true, pal.fg, TextAlign::Left, true));

    let copy_r = RectF::new(r.x + r.w - 108.0, r.y + 3.0, 52.0, 20.0);
    surface.draw_rounded_rect(copy_r, 6.0, Some(Rgba::WHITE.with_alpha(0.12)), None);
    surface.draw_text("Copy", copy_r, &ts(10.0, true, pal.fg, TextAlign::Center, false));
    hits.push(HitRegion { rect: copy_r, action: HitAction::ShelfCopyUrl, is_slider: false });

    let stop_r = RectF::new(r.x + r.w - 52.0, r.y + 3.0, 46.0, 20.0);
    surface.draw_rounded_rect(stop_r, 6.0, Some(Rgba::from_rgb8(244, 63, 94, 0.25)), None);
    surface.draw_text("Stop", stop_r, &ts(10.0, true, Rgba::from_rgb8(255, 155, 143, 1.0), TextAlign::Center, false));
    hits.push(HitRegion { rect: stop_r, action: HitAction::ShelfStopTransfer, is_slider: false });
}
