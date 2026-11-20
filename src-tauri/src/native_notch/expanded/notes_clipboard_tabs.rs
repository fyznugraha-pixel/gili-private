use crate::native_d2d::{D2dCompositionSurface, LucideIcon, RectF, Rgba, TextAlign};

use super::{hovered, ts, ExpandedDrawContext, HitAction, HitRegion, Palette, TextInputTarget};

fn note_dot_color(color: &str) -> Rgba {
    match color {
        "mint" => Rgba::from_rgb8(52, 195, 160, 1.0),
        "amber" => Rgba::from_rgb8(251, 191, 36, 1.0),
        "coral" => Rgba::from_rgb8(248, 113, 113, 1.0),
        _ => Rgba::from_rgb8(56, 130, 246, 1.0),
    }
}

pub(super) fn draw_mini_note_tab(
    surface: &mut D2dCompositionSurface,
    ctx: &ExpandedDrawContext<'_>,
    pal: &Palette,
    area: RectF,
    hits: &mut Vec<HitRegion>,
) {
    let is_en = ctx.snap.language.eq_ignore_ascii_case("en");
    let notes = &ctx.snap.notes;
    let blue = Rgba::from_rgb8(56, 130, 246, 1.0);
    let card_bg = if pal.light { pal.card_bg } else { Rgba::from_rgb8(16, 16, 21, 1.0) };
    let card_bdr = if pal.light { pal.card_border } else { Rgba::from_rgb8(30, 30, 37, 1.0) };

    let count_lbl = if is_en { format!("{} notes", notes.len()) } else { format!("{} catatan", notes.len()) };
    surface.draw_text(&count_lbl, RectF::new(area.x, area.y, 160.0, 26.0), &ts(12.5, true, pal.fg, TextAlign::Left, true));

    let new_lbl = if is_en { "New Note" } else { "Catatan Baru" };
    let new_w = surface.measure_text_width(new_lbl, &ts(11.5, true, Rgba::WHITE, TextAlign::Left, false)) + 34.0;
    let new_r = RectF::new(area.x + area.w - new_w, area.y, new_w, 26.0);
    surface.draw_rounded_rect(new_r, 9.0, Some(blue), None);
    surface.draw_lucide_icon(LucideIcon::Plus, RectF::new(new_r.x + 9.0, new_r.y + 6.5, 13.0, 13.0), Rgba::WHITE, 2.3);
    surface.draw_text(new_lbl, RectF::new(new_r.x + 24.0, new_r.y, new_w - 30.0, 26.0), &ts(11.5, true, Rgba::WHITE, TextAlign::Left, false));
    hits.push(HitRegion { rect: new_r, action: HitAction::NoteNew, is_slider: false });

    let srch_r = RectF::new(new_r.x - 166.0, area.y, 160.0, 26.0);
    surface.draw_rounded_rect(srch_r, 9.0, Some(Rgba::from_rgb8(18, 18, 22, 1.0)), Some((card_bdr, 1.0)));
    surface.draw_lucide_icon(LucideIcon::Search, RectF::new(srch_r.x + 9.0, srch_r.y + 7.0, 12.0, 12.0), pal.sub, 2.0);
    surface.draw_text(if is_en { "Search notes..." } else { "Cari catatan..." }, RectF::new(srch_r.x + 26.0, srch_r.y, 126.0, 26.0), &ts(11.5, false, pal.dim, TextAlign::Left, true));

    let row_y = area.y + 34.0;
    if notes.is_empty() {
        let er = RectF::new(area.x, row_y, area.w, 132.0);
        surface.draw_rounded_rect(er, 16.0, Some(card_bg), Some((card_bdr, 1.0)));
        surface.draw_text(if is_en { "No notes yet. Click New Note to add one." } else { "Belum ada catatan. Klik Catatan Baru." }, er, &ts(12.5, false, pal.sub, TextAlign::Center, true));
        return;
    }

    let cw = (area.w - 20.0) / 3.0;
    for (idx, note) in notes.iter().take(3).enumerate() {
        let cr = RectF::new(area.x + idx as f32 * (cw + 10.0), row_y, cw, 132.0);
        let selected = ctx.selected_note_id == Some(note.id.as_str()) || (ctx.selected_note_id.is_none() && idx == 0);
        let bdr = if selected { blue } else { card_bdr };
        surface.draw_rounded_rect(cr, 16.0, Some(card_bg), Some((bdr, 1.0)));
        hits.push(HitRegion { rect: cr, action: HitAction::NoteSelect(note.id.clone()), is_slider: false });

        let dot_hit = RectF::new(cr.x + 8.0, cr.y + 8.0, 22.0, 22.0);
        surface.draw_ellipse(cr.x + 17.0, cr.y + 19.0, 5.0, 5.0, Some(note_dot_color(&note.color)), None);
        hits.push(HitRegion { rect: dot_hit, action: HitAction::NoteCycleColor(note.id.clone()), is_slider: false });

        let del_r = RectF::new(cr.x + cr.w - 30.0, cr.y + 8.0, 22.0, 22.0);
        let copy_r = RectF::new(del_r.x - 26.0, cr.y + 8.0, 22.0, 22.0);
        let btn_bg = if pal.light { pal.pill_bg } else { Rgba::from_rgb8(29, 29, 37, 1.0) };
        surface.draw_rounded_rect(copy_r, 6.0, Some(if hovered(ctx, copy_r) { pal.pill_hover } else { btn_bg }), None);
        surface.draw_lucide_icon(LucideIcon::Copy, copy_r.inset(5.0, 5.0), pal.sub, 2.0);
        hits.push(HitRegion { rect: copy_r, action: HitAction::NoteCopy(note.id.clone()), is_slider: false });

        surface.draw_rounded_rect(del_r, 6.0, Some(if hovered(ctx, del_r) { Rgba::from_rgb8(244, 63, 94, 0.20) } else { btn_bg }), None);
        surface.draw_lucide_icon(LucideIcon::Trash2, del_r.inset(5.0, 5.0), Rgba::from_rgb8(255, 123, 114, 1.0), 2.0);
        hits.push(HitRegion { rect: del_r, action: HitAction::NoteDelete(note.id.clone()), is_slider: false });

        let caret = if ctx.cursor_blink { "|" } else { "" };
        let title_r = RectF::new(cr.x + 12.0, cr.y + 34.0, cw - 24.0, 22.0);
        let edit_title = selected && ctx.focused_input == Some(TextInputTarget::NoteTitle);
        let title_txt = if edit_title {
            format!("{}{}", ctx.input_buffer, caret)
        } else if note.title.is_empty() {
            if is_en { "Untitled Note".into() } else { "Tanpa Judul".into() }
        } else {
            note.title.clone()
        };
        surface.draw_text(&title_txt, title_r, &ts(13.0, true, pal.fg, TextAlign::Left, true));
        hits.push(HitRegion { rect: title_r, action: HitAction::FocusInput(TextInputTarget::NoteTitle), is_slider: false });

        let body_r = RectF::new(cr.x + 12.0, cr.y + 58.0, cw - 24.0, 62.0);
        let edit_body = selected && ctx.focused_input == Some(TextInputTarget::NoteBody);
        let body_txt = if edit_body {
            format!("{}{}", ctx.input_buffer, caret)
        } else if note.content.trim().is_empty() {
            if is_en { "Write something...".into() } else { "Tulis sesuatu...".into() }
        } else {
            note.content.replace('\n', " ")
        };
        surface.draw_text(&body_txt, body_r, &ts(11.5, false, Rgba::from_rgb8(161, 161, 170, 1.0), TextAlign::Left, false));
        hits.push(HitRegion { rect: body_r, action: HitAction::FocusInput(TextInputTarget::NoteBody), is_slider: false });
    }
}

pub(super) fn draw_clipboard_tab(
    surface: &mut D2dCompositionSurface,
    ctx: &ExpandedDrawContext<'_>,
    pal: &Palette,
    area: RectF,
    hits: &mut Vec<HitRegion>,
) {
    let is_en = ctx.snap.language.eq_ignore_ascii_case("en");
    let items = &ctx.snap.clipboard;
    let card_bg = if pal.light { pal.card_bg } else { Rgba::from_rgb8(28, 28, 30, 0.90) };

    let clr_lbl = if is_en { "Clear" } else { "Hapus" };
    let clr_w = surface.measure_text_width(clr_lbl, &ts(11.0, true, Rgba::WHITE, TextAlign::Left, false)) + 32.0;
    let clr_r = RectF::new(area.x + area.w - clr_w, area.y, clr_w, 28.0);
    if !items.is_empty() {
        let red = Rgba::from_rgb8(255, 69, 58, 1.0);
        surface.draw_rounded_rect(clr_r, 10.0, Some(red.with_alpha(0.12)), Some((red.with_alpha(0.24), 1.0)));
        surface.draw_lucide_icon(LucideIcon::Trash2, RectF::new(clr_r.x + 9.0, clr_r.y + 8.5, 11.0, 11.0), red, 2.0);
        surface.draw_text(clr_lbl, RectF::new(clr_r.x + 23.0, clr_r.y, clr_w - 28.0, 28.0), &ts(11.0, true, red, TextAlign::Left, false));
        hits.push(HitRegion { rect: clr_r, action: HitAction::ClipClearAll, is_slider: false });
    }

    let srch_w = if items.is_empty() { area.w } else { area.w - clr_w - 8.0 };
    let srch_r = RectF::new(area.x, area.y, srch_w, 28.0);
    surface.draw_rounded_rect(srch_r, 10.0, Some(card_bg), Some((Rgba::WHITE.with_alpha(0.10), 1.0)));
    surface.draw_lucide_icon(LucideIcon::Search, RectF::new(srch_r.x + 10.0, srch_r.y + 8.0, 12.0, 12.0), pal.dim, 2.0);
    surface.draw_text("Search clipboard history...", RectF::new(srch_r.x + 28.0, srch_r.y, srch_w - 68.0, 28.0), &ts(11.5, false, pal.dim, TextAlign::Left, true));
    surface.draw_text(&format!("{}", items.len()), RectF::new(srch_r.x + srch_w - 34.0, srch_r.y, 24.0, 28.0), &ts(10.5, true, pal.sub, TextAlign::Right, false));

    let list_y = area.y + 34.0;
    if items.is_empty() {
        let er = RectF::new(area.x, list_y, area.w, (area.h - 36.0).max(60.0));
        surface.draw_lucide_icon(LucideIcon::ClipboardList, RectF::new(er.x + er.w * 0.5 - 10.0, er.y + er.h * 0.5 - 24.0, 20.0, 20.0), pal.dim, 1.8);
        surface.draw_text(if is_en { "No clipboard history" } else { "Belum ada riwayat papan klip" }, RectF::new(er.x, er.y + er.h * 0.5 + 2.0, er.w, 18.0), &ts(12.0, true, pal.sub, TextAlign::Center, true));
        return;
    }

    let mut ordered: Vec<_> = items.iter().collect();
    ordered.sort_by(|a, b| b.pinned.cmp(&a.pinned).then_with(|| b.timestamp_ms.cmp(&a.timestamp_ms)));

    for (i, item) in ordered.into_iter().enumerate() {
        let cy = list_y + i as f32 * 48.0;
        if cy + 42.0 > area.y + area.h + 1.0 { break; }
        let cr = RectF::new(area.x, cy, area.w, 42.0);
        let bdr = if item.pinned { Rgba::from_rgb8(251, 191, 36, 0.40) } else { Rgba::WHITE.with_alpha(0.06) };
        surface.draw_rounded_rect(cr, 14.0, Some(if hovered(ctx, cr) { pal.pill_hover } else { card_bg }), Some((bdr, 1.0)));
        hits.push(HitRegion { rect: cr, action: HitAction::ClipCopy(item.id.clone()), is_slider: false });

        let badge_r = RectF::new(cr.x + 10.0, cr.y + 11.0, 20.0, 20.0);
        let badge_col = if item.pinned { Rgba::from_rgb8(251, 191, 36, 1.0) } else { pal.sub };
        surface.draw_rounded_rect(badge_r, 6.0, Some(badge_col.with_alpha(0.16)), None);
        surface.draw_lucide_icon(if item.pinned { LucideIcon::Pin } else { LucideIcon::FileText }, badge_r.inset(4.5, 4.5), badge_col, 2.0);

        let snippet = item.text.replace('\n', " ");
        let preview = if snippet.trim().is_empty() { "[Image]".to_string() } else { snippet };
        surface.draw_text(&preview, RectF::new(cr.x + 38.0, cr.y + 10.0, cr.w - 102.0, 22.0), &ts(11.5, false, pal.fg, TextAlign::Left, true));

        let del_r = RectF::new(cr.x + cr.w - 30.0, cr.y + 9.0, 24.0, 24.0);
        let pin_r = RectF::new(del_r.x - 28.0, cr.y + 9.0, 24.0, 24.0);
        let pin_bg = if item.pinned { Rgba::from_rgb8(251, 191, 36, 0.20) } else { pal.pill_bg };
        surface.draw_rounded_rect(pin_r, 8.0, Some(pin_bg), None);
        surface.draw_lucide_icon(LucideIcon::Pin, pin_r.inset(6.0, 6.0), if item.pinned { Rgba::from_rgb8(251, 191, 36, 1.0) } else { pal.sub }, 2.0);
        hits.push(HitRegion { rect: pin_r, action: HitAction::ClipPin(item.id.clone()), is_slider: false });

        surface.draw_rounded_rect(del_r, 8.0, Some(pal.pill_bg), None);
        surface.draw_lucide_icon(LucideIcon::Trash2, del_r.inset(6.0, 6.0), Rgba::from_rgb8(255, 69, 58, 1.0), 2.0);
        hits.push(HitRegion { rect: del_r, action: HitAction::ClipDelete(item.id.clone()), is_slider: false });
    }
}
