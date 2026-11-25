use crate::icons::{
    draw_bell_icon, draw_cpu_icon, draw_music_icon, draw_play_triangle, draw_weather_icon,
};
use crate::model::{
    FocusMode, IdleRuntimeState, IdleSize, IdleSlotItem, MediaIdleState, NotchFontSize,
    NotchHitAction, NotchHitMap,
};
use gili_core::color::RgbaColor;
use gili_native_gfx::canvas::GfxCanvas;
use gili_native_gfx::geometry::{FontFamilyKind, PointF, RectF, TextAlign, TextStyle, VAlign};

fn idle_stat_style(color: RgbaColor, tabular: bool) -> TextStyle {
    TextStyle {
        family: FontFamilyKind::Sans,
        size: 10.0,
        weight: 700,
        color,
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: tabular,
        tracking_em: 0.0,
        no_wrap: true,
    }
}

fn slot_item_width(canvas: &GfxCanvas<'_>, item: IdleSlotItem, data: &IdleRuntimeState) -> f32 {
    let style_tab = idle_stat_style(RgbaColor::WHITE, true);
    let style_plain = idle_stat_style(RgbaColor::WHITE, false);
    match item {
        IdleSlotItem::None => 0.0,
        IdleSlotItem::Battery => {
            if let Some(bat) = data.battery {
                if bat.percent <= 100 {
                    let s = format!("{}%", bat.percent);
                    return (canvas.measure_text(&s, style_tab, 200.0).width + 4.0).ceil();
                }
            }
            canvas.measure_text(&data.date_text, style_plain, 200.0).width.ceil()
        }
        IdleSlotItem::Clock => canvas.measure_text(&data.clock_text, style_tab, 200.0).width.ceil(),
        IdleSlotItem::Date => (canvas.measure_text(&data.date_text, style_plain, 200.0).width + 2.0).ceil(),
        IdleSlotItem::Cpu => {
            let s = format!("{}%", data.cpu_usage.round() as i32);
            (canvas.measure_text(&s, style_tab, 200.0).width + 15.0).ceil()
        }
        IdleSlotItem::Ram => {
            let s = format!("{}%", data.ram_usage.round() as i32);
            (canvas.measure_text(&s, style_tab, 200.0).width + 15.0).ceil()
        }
        IdleSlotItem::Netspeed => {
            (canvas.measure_text(&data.net_down_text, style_tab, 200.0).width + 14.0).ceil()
        }
        IdleSlotItem::Ping => {
            let s = data.ping_ms.map(|p| format!("{p}ms")).unwrap_or_else(|| "Off".into());
            (canvas.measure_text(&s, style_tab, 200.0).width + 14.0).ceil()
        }
        IdleSlotItem::Weather => {
            let temp = data.weather.as_ref().map(|w| w.temp.as_str()).unwrap_or("--°");
            (canvas.measure_text(temp, style_plain, 200.0).width + 20.0).ceil()
        }
        IdleSlotItem::Todo => {
            let s = data.pending_todos.to_string();
            (canvas.measure_text(&s, style_tab, 200.0).width + 16.0).ceil()
        }
        IdleSlotItem::Prayer => {
            (canvas.measure_text(&data.prayer_label, style_tab, 200.0).width + 16.0).ceil()
        }
        IdleSlotItem::Fps => {
            let s = format!("{} FPS", data.fps.max(1));
            (canvas.measure_text(&s, style_tab, 200.0).width + 2.0).ceil()
        }
        IdleSlotItem::Notifications => {
            let s = data.unread_notifs.to_string();
            (canvas.measure_text(&s, style_tab, 200.0).width + 16.0).ceil()
        }
        IdleSlotItem::Shelf => {
            let s = data.stashed_files.to_string();
            (canvas.measure_text(&s, style_tab, 200.0).width + 16.0).ceil()
        }
        IdleSlotItem::Smart => {
            if data.focus_mode != FocusMode::Normal {
                let lbl = match data.focus_mode {
                    FocusMode::Gaming => "Game",
                    FocusMode::Dnd => "DND",
                    FocusMode::Sleep => "Sleep",
                    FocusMode::Normal => "",
                };
                (canvas.measure_text(lbl, style_plain, 200.0).width + 16.0).ceil()
            } else if data.pending_todos > 0 {
                let s = data.pending_todos.to_string();
                (canvas.measure_text(&s, style_tab, 200.0).width + 16.0).ceil()
            } else if data.stashed_files > 0 {
                let s = data.stashed_files.to_string();
                (canvas.measure_text(&s, style_tab, 200.0).width + 16.0).ceil()
            } else {
                (canvas.measure_text(&data.date_text, style_plain, 200.0).width + 2.0).ceil()
            }
        }
    }
}

/// Exact port of `measureIdleLayoutWidth` in `IdleLayoutSetting.tsx`.
pub fn measure_idle_layout_width(canvas: &GfxCanvas<'_>, data: &IdleRuntimeState) -> f32 {
    let slots = [data.layout.left, data.layout.center, data.layout.right];
    let mut total_w = 0.0_f32;
    let mut active_count = 0usize;

    for slot in slots {
        let w = slot_item_width(canvas, slot, data);
        if w > 0.0 {
            total_w += w;
            active_count += 1;
        }
    }

    if data.cam_active || data.mic_active {
        let dots = (data.cam_active as u8) + (data.mic_active as u8);
        total_w += if dots == 2 { 22.0 } else { 14.0 };
    }

    let gaps = active_count.saturating_sub(1) as f32;
    let computed = total_w + gaps * data.size.slot_gap() + data.size.side_padding() * 2.0;
    computed.max(data.size.min_width()).round()
}

fn measure_rendered_slot(canvas: &GfxCanvas<'_>, item: IdleSlotItem, data: &IdleRuntimeState) -> f32 {
    let style_tab = idle_stat_style(RgbaColor::WHITE, true);
    let style_plain = idle_stat_style(RgbaColor::WHITE, false);
    match item {
        IdleSlotItem::None => 0.0,
        IdleSlotItem::Battery => {
            if let Some(bat) = data.battery {
                if bat.percent <= 100 {
                    return canvas.measure_text(&format!("{}%", bat.percent), style_tab, 200.0).width;
                }
            }
            canvas.measure_text(&data.date_text, style_plain, 200.0).width
        }
        IdleSlotItem::Clock => canvas.measure_text(&data.clock_text, style_tab, 200.0).width,
        IdleSlotItem::Date => canvas.measure_text(&data.date_text, style_plain, 200.0).width,
        IdleSlotItem::Cpu => 10.5 + 4.0 + canvas.measure_text(&format!("{}%", data.cpu_usage.round() as i32), style_tab, 200.0).width,
        IdleSlotItem::Ram => 10.5 + 4.0 + canvas.measure_text(&format!("{}%", data.ram_usage.round() as i32), style_tab, 200.0).width,
        IdleSlotItem::Weather => {
            let temp = data.weather.as_ref().map(|w| w.temp.as_str()).unwrap_or("28°");
            10.0 + 4.0 + canvas.measure_text(temp, style_plain, 200.0).width
        }
        IdleSlotItem::Ping => {
            let s = data.ping_ms.map(|p| format!("{p}ms")).unwrap_or_else(|| "Off".into());
            6.0 + 4.0 + canvas.measure_text(&s, style_tab, 200.0).width
        }
        IdleSlotItem::Notifications => 10.5 + 4.0 + canvas.measure_text(&data.unread_notifs.to_string(), style_tab, 200.0).width,
        IdleSlotItem::Fps => canvas.measure_text(&format!("{} FPS", data.fps.max(1)), style_tab, 200.0).width,
        IdleSlotItem::Netspeed => {
            let s = if data.net_down_text.is_empty() { "0 KB/s" } else { data.net_down_text.as_str() };
            6.0 + 4.0 + canvas.measure_text(s, style_tab, 200.0).width
        }
        IdleSlotItem::Todo => {
            6.0 + 4.0 + canvas.measure_text(&data.pending_todos.to_string(), style_tab, 200.0).width
        }
        IdleSlotItem::Prayer => {
            let s = if data.prayer_label.is_empty() { "Prayer" } else { data.prayer_label.as_str() };
            6.0 + 4.0 + canvas.measure_text(s, style_tab, 200.0).width
        }
        IdleSlotItem::Shelf => {
            6.0 + 4.0 + canvas.measure_text(&data.stashed_files.to_string(), style_tab, 200.0).width
        }
        IdleSlotItem::Smart => {
            if data.focus_mode != FocusMode::Normal {
                let lbl = match data.focus_mode {
                    FocusMode::Gaming => "Game",
                    FocusMode::Dnd => "DND",
                    FocusMode::Sleep => "Sleep",
                    FocusMode::Normal => "",
                };
                6.0 + 4.0 + canvas.measure_text(lbl, style_plain, 200.0).width
            } else if data.pending_todos > 0 {
                6.0 + 4.0 + canvas.measure_text(&data.pending_todos.to_string(), style_tab, 200.0).width
            } else if data.stashed_files > 0 {
                6.0 + 4.0 + canvas.measure_text(&data.stashed_files.to_string(), style_tab, 200.0).width
            } else {
                canvas.measure_text(&data.date_text, style_plain, 200.0).width
            }
        }
    }
}

fn paint_idle_slot(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    cy: f32,
    item: IdleSlotItem,
    data: &IdleRuntimeState,
    is_light: bool,
) -> f32 {
    let base_color = data.custom_text_color.unwrap_or_else(|| {
        if is_light { RgbaColor::BLACK } else { RgbaColor::rgb(229, 229, 229) }
    });

    let draw_text_at = |canvas: &mut GfxCanvas<'_>, tx: f32, text: &str, color: RgbaColor, tabular: bool| -> f32 {
        let style = idle_stat_style(color, tabular);
        let w = canvas.measure_text(text, style, 200.0).width;
        canvas.draw_text(RectF::new(tx, cy - 8.0, w + 4.0, 16.0), text, style);
        w
    };

    match item {
        IdleSlotItem::None => 0.0,
        IdleSlotItem::Battery => {
            if let Some(bat) = data.battery {
                if bat.percent <= 100 {
                    let color = if bat.is_charging {
                        if is_light { RgbaColor::rgb(4, 120, 87) } else { RgbaColor::rgb(74, 222, 128) }
                    } else if bat.percent <= 20 {
                        if is_light { RgbaColor::rgb(185, 28, 28) } else { RgbaColor::rgb(248, 113, 113) }
                    } else {
                        data.custom_text_color.unwrap_or(if is_light { RgbaColor::BLACK } else { RgbaColor::WHITE })
                    };
                    return draw_text_at(canvas, x, &format!("{}%", bat.percent), color, true);
                }
            }
            draw_text_at(canvas, x, &data.date_text, base_color, false)
        }
        IdleSlotItem::Clock => draw_text_at(canvas, x, &data.clock_text, base_color, true),
        IdleSlotItem::Date => draw_text_at(canvas, x, &data.date_text, base_color, false),
        IdleSlotItem::Weather => {
            let code = data.weather.as_ref().map(|w| w.code).unwrap_or(0);
            let temp = data.weather.as_ref().map(|w| w.temp.as_str()).unwrap_or("28°");
            draw_weather_icon(canvas, RectF::new(x, cy - 5.0, 10.0, 10.0), code);
            let tw = draw_text_at(canvas, x + 14.0, temp, base_color, false);
            14.0 + tw
        }
        IdleSlotItem::Cpu => {
            let icon_color = if is_light { RgbaColor::rgb(109, 40, 217) } else { RgbaColor::rgb(167, 139, 250) };
            draw_cpu_icon(canvas, RectF::new(x, cy - 5.25, 10.5, 10.5), icon_color);
            let s = format!("{}%", data.cpu_usage.round() as i32);
            let tw = draw_text_at(canvas, x + 14.5, &s, base_color, true);
            14.5 + tw
        }
        IdleSlotItem::Ram => {
            let icon_color = if is_light { RgbaColor::rgb(126, 34, 206) } else { RgbaColor::rgb(192, 132, 252) };
            draw_cpu_icon(canvas, RectF::new(x, cy - 5.25, 10.5, 10.5), icon_color);
            let s = format!("{}%", data.ram_usage.round() as i32);
            let tw = draw_text_at(canvas, x + 14.5, &s, base_color, true);
            14.5 + tw
        }
        IdleSlotItem::Ping => {
            let dot_color = match data.ping_ms {
                None => RgbaColor::rgb(255, 69, 58),
                Some(p) if p <= 60 => RgbaColor::rgb(48, 209, 88),
                Some(p) if p <= 130 => RgbaColor::rgb(255, 159, 10),
                Some(_) => RgbaColor::rgb(255, 69, 58),
            };
            canvas.fill_circle(PointF::new(x + 3.0, cy), 3.0, dot_color);
            let s = data.ping_ms.map(|p| format!("{p}ms")).unwrap_or_else(|| "Off".into());
            let tw = draw_text_at(canvas, x + 10.0, &s, base_color, true);
            10.0 + tw
        }
        IdleSlotItem::Notifications => {
            draw_bell_icon(canvas, RectF::new(x, cy - 5.25, 10.5, 10.5), RgbaColor::rgb(129, 140, 248), 1.2);
            let txt_col = data.custom_text_color.unwrap_or(RgbaColor::rgb(165, 180, 252));
            let tw = draw_text_at(canvas, x + 14.5, &data.unread_notifs.to_string(), txt_col, true);
            14.5 + tw
        }
        IdleSlotItem::Fps => {
            draw_text_at(canvas, x, &format!("{} FPS", data.fps.max(1)), base_color, true)
        }
        IdleSlotItem::Netspeed => {
            canvas.fill_circle(PointF::new(x + 3.0, cy), 3.0, RgbaColor::rgb(56, 189, 248));
            let s = if data.net_down_text.is_empty() { "0 KB/s" } else { data.net_down_text.as_str() };
            let tw = draw_text_at(canvas, x + 10.0, s, base_color, true);
            10.0 + tw
        }
        IdleSlotItem::Todo => {
            canvas.fill_circle(PointF::new(x + 3.0, cy), 3.0, RgbaColor::rgb(56, 130, 246));
            let tw = draw_text_at(canvas, x + 10.0, &data.pending_todos.to_string(), base_color, true);
            10.0 + tw
        }
        IdleSlotItem::Prayer => {
            canvas.fill_circle(PointF::new(x + 3.0, cy), 3.0, RgbaColor::rgb(48, 209, 88));
            let s = if data.prayer_label.is_empty() { "Prayer" } else { data.prayer_label.as_str() };
            let tw = draw_text_at(canvas, x + 10.0, s, base_color, true);
            10.0 + tw
        }
        IdleSlotItem::Shelf => {
            canvas.fill_circle(PointF::new(x + 3.0, cy), 3.0, RgbaColor::rgb(251, 191, 36));
            let tw = draw_text_at(canvas, x + 10.0, &data.stashed_files.to_string(), base_color, true);
            10.0 + tw
        }
        IdleSlotItem::Smart => {
            if data.focus_mode != FocusMode::Normal {
                let (dot_col, lbl) = match data.focus_mode {
                    FocusMode::Gaming => (RgbaColor::rgb(244, 63, 94), "Game"),
                    FocusMode::Dnd => (RgbaColor::rgb(99, 102, 241), "DND"),
                    FocusMode::Sleep => (RgbaColor::rgb(20, 184, 166), "Sleep"),
                    FocusMode::Normal => (RgbaColor::WHITE, ""),
                };
                canvas.fill_circle(PointF::new(x + 3.0, cy), 3.0, dot_col);
                let tw = draw_text_at(canvas, x + 10.0, lbl, base_color, false);
                10.0 + tw
            } else if data.pending_todos > 0 {
                canvas.fill_circle(PointF::new(x + 3.0, cy), 3.0, RgbaColor::rgb(56, 130, 246));
                let tw = draw_text_at(canvas, x + 10.0, &data.pending_todos.to_string(), base_color, true);
                10.0 + tw
            } else if data.stashed_files > 0 {
                canvas.fill_circle(PointF::new(x + 3.0, cy), 3.0, RgbaColor::rgb(251, 191, 36));
                let tw = draw_text_at(canvas, x + 10.0, &data.stashed_files.to_string(), base_color, true);
                10.0 + tw
            } else {
                draw_text_at(canvas, x, &data.date_text, base_color, false)
            }
        }
    }
}

pub fn paint_idle_bar(
    canvas: &mut GfxCanvas<'_>,
    body_rect: RectF,
    data: &IdleRuntimeState,
    is_light: bool,
    hit_map: &mut NotchHitMap,
) {
    hit_map.push(body_rect, NotchHitAction::ExpandNotch);

    let items: Vec<IdleSlotItem> = [data.layout.left, data.layout.center, data.layout.right]
        .into_iter()
        .filter(|&it| it != IdleSlotItem::None)
        .collect();

    let gap = data.size.slot_gap();
    let has_privacy = data.cam_active || data.mic_active;
    let privacy_w = match (data.cam_active, data.mic_active) {
        (true, true) => 8.0 + 6.0 + 8.0 + 2.0,
        (true, false) | (false, true) => 8.0 + 2.0,
        (false, false) => 0.0,
    };

    let mut content_w = 0.0_f32;
    for (idx, &it) in items.iter().enumerate() {
        if idx > 0 {
            content_w += gap;
        }
        content_w += measure_rendered_slot(canvas, it, data);
    }
    if has_privacy {
        if !items.is_empty() {
            content_w += gap;
        }
        content_w += privacy_w;
    }

    let mut cursor_x = body_rect.center_x() - content_w * 0.5;
    let cy = body_rect.center_y();

    for (idx, &it) in items.iter().enumerate() {
        if idx > 0 {
            cursor_x += gap;
        }
        let w = paint_idle_slot(canvas, cursor_x, cy, it, data, is_light);
        hit_map.push(RectF::new(cursor_x, body_rect.y, w, body_rect.h), NotchHitAction::IdleSlotClick(it));
        cursor_x += w;
    }

    if has_privacy {
        if !items.is_empty() {
            cursor_x += gap;
        }
        cursor_x += 2.0; // ml-0.5
        if data.cam_active {
            canvas.fill_circle(PointF::new(cursor_x + 4.0, cy), 4.0, RgbaColor::rgb(48, 209, 88));
            cursor_x += 8.0 + 6.0;
        }
        if data.mic_active {
            canvas.fill_circle(PointF::new(cursor_x + 4.0, cy), 4.0, RgbaColor::rgb(255, 159, 10));
        }
    }
}

pub fn paint_compact_pill(canvas: &mut GfxCanvas<'_>, body_rect: RectF, is_light: bool, hit_map: &mut NotchHitMap) {
    hit_map.push(body_rect, NotchHitAction::ExpandNotch);
    let bar = RectF::new(body_rect.center_x() - 12.0, body_rect.center_y() - 1.0, 24.0, 2.0);
    let color = if is_light {
        RgbaColor::new(0, 0, 0, 0.70)
    } else {
        RgbaColor::new(255, 255, 255, 0.70)
    };
    canvas.fill_rounded_rect(bar, 1.0, color);
}

pub fn paint_media_idle_pill(
    canvas: &mut GfxCanvas<'_>,
    body_rect: RectF,
    media: &MediaIdleState,
    idle_size: IdleSize,
    font_size: NotchFontSize,
    is_light: bool,
    custom_text_color: Option<RgbaColor>,
    hit_map: &mut NotchHitMap,
) {
    hit_map.push(body_rect, NotchHitAction::ExpandNotch);

    let pad_x = 12.0; // px-3
    let gap = 10.0; // gap-2.5
    let art_sz = if idle_size == IdleSize::Compact { 26.0 } else { 32.0 };
    let art_r: f32 = if idle_size == IdleSize::Compact { 7.0 } else { 9.0 };
    let cy = body_rect.center_y();

    let art_rect = RectF::new(body_rect.x + pad_x, cy - art_sz * 0.5, art_sz, art_sz);
    let inner_art = art_rect.inset(1.0, 1.0);
    let inner_r = (art_r - 1.0).max(0.0);
    let clipped = canvas.push_clip_rounded_rect(inner_art, inner_r);
    if let Some(bmp) = &media.artwork {
        canvas.draw_bitmap_bgra(inner_art, bmp.width, bmp.height, &bmp.bgra_premul, 1.0);
    } else {
        let bg = if is_light { RgbaColor::new(0, 0, 0, 0.06) } else { RgbaColor::new(38, 38, 38, 0.80) };
        canvas.fill_rect(inner_art, bg);
        let icon_col = if is_light { RgbaColor::rgb(3, 105, 161) } else { RgbaColor::rgb(56, 189, 248) };
        draw_music_icon(canvas, RectF::new(art_rect.center_x() - 10.0, art_rect.center_y() - 10.0, 20.0, 20.0), icon_col, 1.7);
    }
    if clipped {
        canvas.pop_layer();
    }
    canvas.stroke_rounded_rect(art_rect.inset(0.5, 0.5), (art_r - 0.5).max(0.0), RgbaColor::new(255, 255, 255, 0.10), 1.0);

    // Right AudioVisualizer (w-6 = 24px)
    let viz_w = 24.0;
    let viz_x = body_rect.right() - pad_x - viz_w;
    let viz_rect = RectF::new(viz_x, cy - 12.0, viz_w, 24.0);
    hit_map.push(viz_rect, NotchHitAction::ToggleMediaPlay);

    if media.is_playing {
        let bar_color = if is_light { RgbaColor::rgb(2, 132, 199) } else { RgbaColor::rgb(56, 189, 248) };
        let bar_w = 2.5;
        let bar_gap = 2.5;
        let total_bars_w = 4.0 * bar_w + 3.0 * bar_gap;
        let start_x = viz_rect.center_x() - total_bars_w * 0.5;
        for (i, &lvl) in media.eq_levels.iter().enumerate() {
            let h = (14.0 * lvl.clamp(0.28, 1.0)).max(3.5);
            let bx = start_x + i as f32 * (bar_w + bar_gap);
            canvas.fill_rounded_rect(RectF::new(bx, cy - h * 0.5, bar_w, h), bar_w * 0.5, bar_color);
        }
    } else {
        let (btn_bg, btn_fg) = if is_light {
            (RgbaColor::new(2, 132, 199, 0.15), RgbaColor::rgb(2, 132, 199))
        } else {
            (RgbaColor::new(56, 189, 248, 0.18), RgbaColor::rgb(56, 189, 248))
        };
        canvas.fill_circle(PointF::new(viz_rect.center_x(), cy), 12.0, btn_bg);
        draw_play_triangle(canvas, RectF::new(viz_rect.center_x() - 6.0, cy - 6.0, 12.0, 12.0), btn_fg);
    }

    let text_x = art_rect.right() + gap;
    let text_w = (viz_x - gap - text_x).max(20.0);

    let (title_sz, artist_sz): (f32, f32) = match font_size {
        NotchFontSize::Small => (12.0, 9.5),
        NotchFontSize::Default => (13.0, 10.5),
        NotchFontSize::Large => (14.5, 11.5),
    };
    let title_color = custom_text_color.unwrap_or(if is_light { RgbaColor::rgb(29, 29, 31) } else { RgbaColor::WHITE });
    let artist_color = custom_text_color
        .map(|c| c.with_alpha(0.75))
        .unwrap_or(if is_light { RgbaColor::rgb(82, 82, 82) } else { RgbaColor::new(255, 255, 255, 0.55) });

    let title_h = (title_sz * 1.2 + 2.0).round();
    let artist_h = (artist_sz * 1.2 + 2.0).round();
    let stack_h = title_h + 1.0 + artist_h;
    let top_y = cy - stack_h * 0.5;

    let title_style = TextStyle {
        family: FontFamilyKind::Sans,
        size: title_sz,
        weight: 600,
        color: title_color,
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: -0.025,
        no_wrap: true,
    };
    canvas.draw_text_ellipsis(RectF::new(text_x, top_y, text_w, title_h), &media.title, title_style);

    let artist_style = TextStyle {
        family: FontFamilyKind::Sans,
        size: artist_sz,
        weight: 500,
        color: artist_color,
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.0,
        no_wrap: true,
    };
    canvas.draw_text_ellipsis(RectF::new(text_x, top_y + title_h + 1.0, text_w, artist_h), &media.artist, artist_style);
}
