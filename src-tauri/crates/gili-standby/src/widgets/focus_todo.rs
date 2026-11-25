use crate::icons::{draw_pause_icon, draw_play_icon, draw_rotate_ccw_icon, draw_timer_icon};
use crate::model::{StandbyPomodoroMode, StandbyPomodoroState, StandbyTodoItem};
use gili_core::color::RgbaColor;
use gili_core::i18n::Language;
use gili_core::theme::StandbyPalette;
use gili_native_gfx::{FontFamilyKind, GfxCanvas, PointF, RectF, TextAlign, TextStyle, VAlign};

/// 1:1 Direct2D port of src/components/standby/widgets/StandbyFocusTodoWidget.tsx (Pomodoro mode)
pub fn paint_pomodoro_widget(
    canvas: &mut GfxCanvas<'_>,
    bounds: RectF,
    viewport_w: f32,
    viewport_h: f32,
    palette: &StandbyPalette,
    language: Language,
    pomo: &StandbyPomodoroState,
) {
    let pad_x = if viewport_w >= 640.0 { 20.0 } else { 12.0 };
    let inner = bounds.inset(pad_x, 8.0);

    let mode_label = match pomo.mode {
        StandbyPomodoroMode::Focus => if language.is_id() { "SESI FOKUS" } else { "FOCUS" },
        StandbyPomodoroMode::ShortBreak => if language.is_id() { "ISTIRAHAT SINGKAT" } else { "SHORT BREAK" },
        StandbyPomodoroMode::LongBreak => if language.is_id() { "ISTIRAHAT PANJANG" } else { "LONG BREAK" },
    };

    // Top centered label with Timer icon
    let hdr_style = TextStyle {
        family: FontFamilyKind::Sans,
        size: 12.5,
        weight: 700,
        color: palette.text_secondary,
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.08,
        no_wrap: true,
    };
    let hm = canvas.measure_text(mode_label, hdr_style, inner.w);
    let hdr_w = 15.0 + 8.0 + hm.width;
    let hdr_x = inner.center_x() - hdr_w * 0.5;
    let hdr_h = 18.75;
    draw_timer_icon(canvas, hdr_x, inner.y + (hdr_h - 15.0) * 0.5, 15.0, palette.accent);
    canvas.draw_text(
        RectF::new(hdr_x + 23.0, inner.y, hm.width + 6.0, hdr_h),
        mode_label,
        hdr_style,
    );

    // Bottom button bar (py-2 + text-[14px] leading-normal = 37px)
    let btn_h = 37.0;
    let btn_y = inner.bottom() - btn_h;
    let btn_label = if pomo.running {
        if language.is_id() { "Jeda" } else { "Pause" }
    } else if language.is_id() {
        "Mulai"
    } else {
        "Start"
    };
    let btn_style = TextStyle {
        family: FontFamilyKind::Sans,
        size: 14.0,
        weight: 600,
        color: RgbaColor::BLACK,
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.0,
        no_wrap: true,
    };
    let bm = canvas.measure_text(btn_label, btn_style, 140.0);
    let primary_w = 20.0 + 15.0 + 6.0 + bm.width + 20.0;
    let total_btn_w = primary_w + 12.0 + 36.0;
    let bx = inner.center_x() - total_btn_w * 0.5;
    let accent = if palette.night {
        palette.text_primary
    } else {
        RgbaColor::rgb(0xff, 0x9f, 0x0a)
    };

    canvas.fill_rounded_rect(RectF::new(bx, btn_y, primary_w, btn_h), btn_h * 0.5, accent);
    if pomo.running {
        draw_pause_icon(canvas, bx + 20.0, btn_y + (btn_h - 15.0) * 0.5, 15.0, RgbaColor::BLACK);
    } else {
        draw_play_icon(canvas, bx + 20.0, btn_y + (btn_h - 15.0) * 0.5, 15.0, RgbaColor::BLACK);
    }
    canvas.draw_text(
        RectF::new(bx + 20.0 + 15.0 + 6.0, btn_y, bm.width + 6.0, btn_h),
        btn_label,
        btn_style,
    );

    let reset_x = bx + primary_w + 12.0;
    canvas.fill_circle(
        PointF::new(reset_x + 18.0, btn_y + 18.0),
        18.0,
        palette.control_bg,
    );
    draw_rotate_ccw_icon(
        canvas,
        reset_x + (36.0 - 15.0) * 0.5,
        btn_y + (36.0 - 15.0) * 0.5,
        15.0,
        palette.text_primary,
    );

    // Center circular progress ring
    let ring_box = (viewport_w * 0.22).min(viewport_h * 0.27).clamp(140.0, 230.0);
    let avail_top = inner.y + hdr_h;
    let avail_h = (btn_y - avail_top).max(ring_box);
    let dial_d = ring_box.min(avail_h).min(inner.w);
    let cy = avail_top + avail_h * 0.5;
    let cx = inner.center_x();
    let s = dial_d / 160.0;
    let r = 66.0 * s;
    let sw = 8.0 * s;

    canvas.stroke_circle(PointF::new(cx, cy), r, palette.muted_chip_bg, sw);
    let progress = if pomo.total_sec > 0 {
        (1.0 - (pomo.remaining_sec as f32 / pomo.total_sec as f32)).clamp(0.0, 1.0)
    } else {
        0.0
    };
    canvas.draw_arc(PointF::new(cx, cy), r, -90.0, 360.0 * progress, accent, sw, true);

    let time_str = format!("{:02}:{:02}", pomo.remaining_sec / 60, pomo.remaining_sec % 60);
    let time_size = (viewport_w * 0.03).min(viewport_h * 0.05).clamp(26.0, 44.0);
    canvas.draw_text(
        RectF::new(cx - dial_d * 0.48, cy - time_size * 0.7, dial_d * 0.96, time_size * 1.4),
        &time_str,
        TextStyle {
            family: FontFamilyKind::Sans,
            size: time_size,
            weight: 700,
            color: palette.text_primary,
            align: TextAlign::Center,
            valign: VAlign::Center,
            tabular_nums: true,
            tracking_em: -0.025,
            no_wrap: true,
        },
    );
}

/// 1:1 Direct2D port of src/components/standby/widgets/StandbyFocusTodoWidget.tsx (Todo mode)
pub fn paint_todo_widget(
    canvas: &mut GfxCanvas<'_>,
    bounds: RectF,
    viewport_w: f32,
    viewport_h: f32,
    palette: &StandbyPalette,
    language: Language,
    todos: &[StandbyTodoItem],
) {
    let pad_x = if viewport_w >= 640.0 { 20.0 } else { 12.0 };
    let inner = bounds.inset(pad_x, 8.0);

    let done_count = todos.iter().filter(|t| t.completed).count();
    let pending: Vec<&StandbyTodoItem> = todos.iter().filter(|t| !t.completed).take(5).collect();

    let hdr_col = if palette.night {
        palette.text_primary
    } else {
        RgbaColor::rgb(0x0a, 0x84, 0xff)
    };
    let hdr_h = 19.5;
    canvas.draw_text(
        RectF::new(inner.x, inner.y, inner.w * 0.7, hdr_h),
        if language.is_id() { "DAFTAR TUGAS" } else { "REMINDERS" },
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 12.5,
            weight: 700,
            color: hdr_col,
            align: TextAlign::Left,
            valign: VAlign::Center,
            tabular_nums: false,
            tracking_em: 0.08,
            no_wrap: true,
        },
    );

    let count_str = format!("{}/{}", done_count, todos.len());
    canvas.draw_text(
        RectF::new(inner.x + inner.w * 0.6, inner.y, inner.w * 0.4, hdr_h),
        &count_str,
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 13.0,
            weight: 500,
            color: palette.text_secondary,
            align: TextAlign::Right,
            valign: VAlign::Center,
            tabular_nums: true,
            tracking_em: 0.0,
            no_wrap: true,
        },
    );

    let item_fs = (viewport_w * 0.014).min(viewport_h * 0.024).clamp(15.0, 19.0);
    let row_h = (item_fs * 1.5).max(20.0) + 21.0; // py-2.5 (20px) + 1px border-b
    let gap = 8.0;
    let total_list_h = if pending.is_empty() {
        0.0
    } else {
        (pending.len() as f32) * row_h + ((pending.len() - 1) as f32) * gap
    };
    let list_area_y = inner.y + hdr_h + 12.0;
    let list_area_h = (inner.bottom() - list_area_y).max(total_list_h);
    let mut cur_y = list_area_y + (list_area_h - total_list_h) * 0.5;

    for item in pending {
        let cy = cur_y + row_h * 0.5;
        canvas.stroke_circle(
            PointF::new(inner.x + 10.0, cy),
            9.5,
            palette.text_secondary.with_alpha(0.9),
            1.2,
        );
        canvas.draw_text_ellipsis(
            RectF::new(inner.x + 34.0, cur_y, inner.w - 34.0, row_h),
            &item.text,
            TextStyle {
                family: FontFamilyKind::Sans,
                size: item_fs,
                weight: 500,
                color: palette.text_primary.with_alpha(0.9),
                align: TextAlign::Left,
                valign: VAlign::Center,
                tabular_nums: false,
                tracking_em: 0.0,
                no_wrap: true,
            },
        );
        canvas.draw_line(
            PointF::new(inner.x, cur_y + row_h),
            PointF::new(inner.right(), cur_y + row_h),
            palette.card_border,
            1.0,
            false,
        );
        cur_y += row_h + gap;
    }
}
