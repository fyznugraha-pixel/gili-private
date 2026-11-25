use crate::icons::{
    draw_bar_mode_icon, draw_card_mode_icon, draw_pin_icon, draw_return_notch_icon,
    draw_rotate_cw_icon, draw_share_icon,
};
use crate::model::{MiniPlayerMode, MiniPlayerState};
use crate::renderer::{MiniPlayerHitAction, MiniPlayerHitMap};
use gili_core::color::RgbaColor;
use gili_native_gfx::{FontFamilyKind, GfxCanvas, RectF, TextAlign, TextStyle, VAlign};

const ACCENT_BLUE: RgbaColor = RgbaColor::rgb(59, 157, 248);

/// Paints the 36px hover toolbar (mode segmented pill, provider pill, refresh, offset pill,
/// optional share button, pin button, return-to-notch button) using exact CSS Flexbox
/// `justify-between gap-2` layout and registers exact hit targets.
pub fn paint_miniplayer_toolbar(
    canvas: &mut GfxCanvas<'_>,
    rect: RectF,
    state: &MiniPlayerState,
    hits: &mut MiniPlayerHitMap,
) {
    let white = RgbaColor::WHITE;
    let cy = rect.center_y();

    canvas.push_clip_rect(rect);

    // Drag region covers the toolbar strip (buttons below win hit priority because they are added after)
    hits.push(rect, MiniPlayerHitAction::ToolbarDrag);

    // --- Left: Mode Segmented Switcher (2x 28px buttons + 2px gap + 2px pad = 62x32) ---
    let seg_rect = RectF::new(rect.x, cy - 16.0, 62.0, 32.0);
    canvas.fill_rounded_rect(seg_rect, 11.0, white.with_alpha(0.10));

    let bar_btn = RectF::new(seg_rect.x + 2.0, seg_rect.y + 2.0, 28.0, 28.0);
    let card_btn = RectF::new(bar_btn.right() + 2.0, seg_rect.y + 2.0, 28.0, 28.0);

    if state.mode == MiniPlayerMode::Bar {
        canvas.fill_rounded_rect(bar_btn, 9.0, white.with_alpha(0.25));
    } else {
        canvas.fill_rounded_rect(card_btn, 9.0, white.with_alpha(0.25));
    }
    draw_bar_mode_icon(
        canvas,
        bar_btn.center_x(),
        bar_btn.center_y(),
        15.0,
        if state.mode == MiniPlayerMode::Bar { white } else { white.with_alpha(0.60) },
    );
    draw_card_mode_icon(
        canvas,
        card_btn.center_x(),
        card_btn.center_y(),
        15.0,
        if state.mode == MiniPlayerMode::Card { white } else { white.with_alpha(0.60) },
    );
    hits.push(bar_btn, MiniPlayerHitAction::SetMode(MiniPlayerMode::Bar));
    hits.push(card_btn, MiniPlayerHitAction::SetMode(MiniPlayerMode::Card));

    // --- Measure Right Group widths to match CSS `justify-between gap-2` identically ---
    let src_style = TextStyle {
        family: FontFamilyKind::Sans,
        size: 10.0,
        weight: 500,
        color: white.with_alpha(0.60),
        align: TextAlign::Left,
        valign: VAlign::Center,
        no_wrap: true,
        ..Default::default()
    };
    let label_style = TextStyle {
        family: FontFamilyKind::Sans,
        size: 11.0,
        weight: 500,
        color: white.with_alpha(0.90),
        align: TextAlign::Left,
        valign: VAlign::Center,
        no_wrap: true,
        ..Default::default()
    };
    let prov_label = state.provider.label();
    let src_w = canvas.measure_text("Src:", src_style, 60.0).width.max(19.0);
    let lbl_w = canvas.measure_text(prov_label, label_style, 80.0).width + 0.8;
    let full_prov_w = src_w + 4.0 + lbl_w + 18.0; // px-2 (16) + 2px border

    let offset = state.lyrics.offset_sec;
    let offset_text = if offset.abs() < 0.05 {
        "0.0s".to_string()
    } else if offset > 0.0 {
        format!("+{offset:.1}s")
    } else {
        format!("{offset:.1}s")
    };
    let mono_style = TextStyle {
        family: FontFamilyKind::Mono,
        size: 11.0,
        weight: 400,
        color: white.with_alpha(0.90),
        align: TextAlign::Center,
        valign: VAlign::Center,
        no_wrap: true,
        ..Default::default()
    };
    let sign_style = TextStyle {
        family: FontFamilyKind::Mono,
        size: 13.0,
        weight: 700,
        color: white.with_alpha(0.60),
        align: TextAlign::Center,
        valign: VAlign::Center,
        no_wrap: true,
        ..Default::default()
    };
    let minus_w = (canvas.measure_text("-", sign_style, 40.0).width + 4.0).max(11.2);
    let val_w = canvas.measure_text(&offset_text, mono_style, 80.0).width.max(24.2);
    let plus_w = (canvas.measure_text("+", sign_style, 40.0).width + 4.0).max(11.2);
    let full_offset_pill_w = minus_w + val_w + plus_w + 16.0 + 22.0;

    let show_share = state.lyrics.has_shareable_lines();
    let actions_w = if show_share { 28.0 * 3.0 + 4.0 } else { 28.0 * 2.0 + 2.0 };
    let avail_right = (rect.right() - (seg_rect.right() + 6.0)).max(0.0);
    let full_right_w = full_prov_w + 6.0 + 28.0 + 6.0 + full_offset_pill_w + 6.0 + actions_w;
    let compact = full_right_w > avail_right;

    let (show_src_prefix, prov_w, off_pad, off_gap, ctrl_gap) = if compact {
        (false, lbl_w + 14.0, 6.0, 4.0, 3.0)
    } else {
        (true, full_prov_w, 11.0, 8.0, 6.0)
    };
    let offset_pill_w = minus_w + val_w + plus_w + off_gap * 2.0 + off_pad * 2.0;
    let right_total_w = prov_w + ctrl_gap + 28.0 + ctrl_gap + offset_pill_w + ctrl_gap + actions_w;

    let mut x = (rect.right() - right_total_w).max(seg_rect.right() + 6.0);

    // 1. Lyrics Provider Pill: `Src: Auto` (compact: `Auto` in Card mode so Pin/Return never clip)
    let prov_rect = RectF::new(x, cy - 13.0, prov_w, 26.0);
    canvas.fill_rounded_rect(prov_rect, 13.0, white.with_alpha(0.10));
    canvas.stroke_rounded_rect(prov_rect.inset(0.5, 0.5), 12.5, white.with_alpha(0.15), 1.0);
    if show_src_prefix {
        canvas.draw_text(RectF::new(prov_rect.x + 9.0, prov_rect.y, src_w + 2.0, prov_rect.h), "Src:", src_style);
        canvas.draw_text(
            RectF::new(prov_rect.x + 9.0 + src_w + 4.0, prov_rect.y, lbl_w + 2.0, prov_rect.h),
            prov_label,
            label_style,
        );
    } else {
        canvas.draw_text(
            RectF::new(prov_rect.x + 7.0, prov_rect.y, lbl_w + 2.0, prov_rect.h),
            prov_label,
            label_style,
        );
    }
    hits.push(prov_rect, MiniPlayerHitAction::CycleProvider);
    x = prov_rect.right() + ctrl_gap;

    // 2. Refresh Lyrics Button (28x28)
    let refresh_btn = RectF::new(x, cy - 14.0, 28.0, 28.0);
    let refresh_color = if state.is_refreshing {
        ACCENT_BLUE
    } else {
        white.with_alpha(0.75)
    };
    let spin_deg = if state.is_refreshing {
        (state.eq_phase_sec * 360.0) % 360.0
    } else {
        0.0
    };
    draw_rotate_cw_icon(
        canvas,
        refresh_btn.center_x(),
        refresh_btn.center_y(),
        13.0,
        refresh_color,
        spin_deg,
    );
    hits.push(refresh_btn, MiniPlayerHitAction::RefreshLyrics);
    x = refresh_btn.right() + ctrl_gap;

    // 3. Offset Pill: `- 0.0s +`
    let offset_rect = RectF::new(x, cy - 13.0, offset_pill_w, 26.0);
    canvas.fill_rounded_rect(offset_rect, 13.0, white.with_alpha(0.05));
    canvas.stroke_rounded_rect(offset_rect.inset(0.5, 0.5), 12.5, white.with_alpha(0.15), 1.0);

    let minus_rect = RectF::new(offset_rect.x + off_pad, offset_rect.y - 0.5, minus_w, offset_rect.h);
    let val_rect = RectF::new(minus_rect.right() + off_gap, offset_rect.y - 0.5, val_w, offset_rect.h);
    let plus_rect = RectF::new(val_rect.right() + off_gap, offset_rect.y - 0.5, plus_w, offset_rect.h);

    canvas.draw_text(minus_rect, "-", sign_style);
    canvas.draw_text(val_rect, &offset_text, mono_style);
    canvas.draw_text(plus_rect, "+", sign_style);

    hits.push(
        RectF::new(offset_rect.x, offset_rect.y, minus_rect.right() - offset_rect.x + 3.0, offset_rect.h),
        MiniPlayerHitAction::OffsetDelta(-0.2),
    );
    hits.push(val_rect, MiniPlayerHitAction::OffsetReset);
    hits.push(
        RectF::new(plus_rect.x - 3.0, offset_rect.y, offset_rect.right() - (plus_rect.x - 3.0), offset_rect.h),
        MiniPlayerHitAction::OffsetDelta(0.2),
    );
    x = offset_rect.right() + ctrl_gap;

    // 4. Optional Share Button (28x28)
    if show_share {
        let share_btn = RectF::new(x, cy - 14.0, 28.0, 28.0);
        draw_share_icon(
            canvas,
            share_btn.center_x(),
            share_btn.center_y(),
            13.0,
            white.with_alpha(0.70),
        );
        hits.push(share_btn, MiniPlayerHitAction::ShareLyrics);
        x = share_btn.right() + 2.0;
    }

    // 5. Pin Button (28x28)
    let pin_btn = RectF::new(x, cy - 14.0, 28.0, 28.0);
    if state.is_pinned {
        canvas.fill_rounded_rect(pin_btn, 9.0, white.with_alpha(0.25));
    }
    draw_pin_icon(
        canvas,
        pin_btn.center_x(),
        pin_btn.center_y(),
        15.0,
        if state.is_pinned { ACCENT_BLUE } else { white.with_alpha(0.70) },
    );
    hits.push(pin_btn, MiniPlayerHitAction::TogglePin);
    x = pin_btn.right() + 2.0;

    // 6. Return-to-Notch Button (28x28)
    let return_btn = RectF::new(x, cy - 14.0, 28.0, 28.0);
    draw_return_notch_icon(
        canvas,
        return_btn.center_x(),
        return_btn.center_y(),
        15.0,
        white.with_alpha(0.70),
    );
    hits.push(return_btn, MiniPlayerHitAction::ReturnToNotch);

    canvas.pop_clip();
}
