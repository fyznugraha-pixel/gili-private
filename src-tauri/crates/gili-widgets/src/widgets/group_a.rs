use crate::config::WidgetSize;
use crate::layout::{RectF, SceneNode, TextAlign};
use crate::providers::AgendaItem;
use crate::widgets::{
    action_pill, empty_state_nodes, is_english, local_datetime_parts, localized_day_name,
    localized_month_name, localized_short_month_name, text_node, WidgetBuildCtx,
};

pub fn days_in_month(year: i32, month: u32) -> u32 {
    let leap = (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
    match month {
        1 | 3 | 5 | 7 | 8 | 10 | 12 => 31,
        4 | 6 | 9 | 11 => 30,
        2 => {
            if leap {
                29
            } else {
                28
            }
        }
        _ => 30,
    }
}

/// Returns Sunday-based index (`0 = Minggu .. 6 = Sabtu`) for day 1 of `(year, month)`.
pub fn first_weekday_of_month(year: i32, month: u32) -> u32 {
    const OFFSETS: [i32; 12] = [0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4];
    let mut y = year;
    if month < 3 {
        y -= 1;
    }
    let m_idx = (month as usize).saturating_sub(1).min(11);
    ((y + y / 4 - y / 100 + y / 400 + OFFSETS[m_idx] + 1).rem_euclid(7)) as u32
}

fn shift_year_month(year: i32, month: u32, offset: i32) -> (i32, u32) {
    let total = year * 12 + (month as i32 - 1) + offset;
    let ny = total.div_euclid(12);
    let nm = (total.rem_euclid(12) + 1) as u32;
    (ny, nm)
}

fn push_month_nav_buttons(
    ctx: &WidgetBuildCtx<'_>,
    nodes: &mut Vec<SceneNode>,
    right_edge: f32,
    y: f32,
    h: f32,
    slot_id: &str,
) {
    let bw = 18.0_f32;
    let bh = h.min(18.0).max(15.0);
    let by = y + (h - bh) * 0.5;
    let next_x = right_edge - bw;
    let prev_x = next_x - bw - 4.0;
    let pill_stroke = ctx.pal.inner_border.map(|b| (b.with_alpha(b.a * 0.55), 0.7));

    for (x, glyph, act) in [
        (prev_x, "<", format!("cal_month_prev:{slot_id}")),
        (next_x, ">", format!("cal_month_next:{slot_id}")),
    ] {
        let rc = RectF::new(x, by, bw, bh);
        nodes.push(SceneNode::RoundedRect {
            rect: rc,
            radius: 5.5,
            smoothing: 0.4,
            fill: Some(ctx.pal.surface_chip),
            stroke: pill_stroke,
            interactive_action: Some(act),
        });
        nodes.push(text_node(
            RectF::new(x, by - 0.5, bw, bh),
            glyph,
            10.5,
            700,
            ctx.pal.secondary,
            TextAlign::Center,
            false,
        ));
    }
}

fn push_month_grid_nodes(
    ctx: &WidgetBuildCtx<'_>,
    nodes: &mut Vec<SceneNode>,
    grid_rect: RectF,
    year: i32,
    month: u32,
    today_opt: Option<u32>,
    mark_events: bool,
) {
    let total_days = days_in_month(year, month);
    let first_dow = first_weekday_of_month(year, month);
    let week_rows = ((first_dow + total_days + 6) / 7).clamp(4, 6);
    let total_rows = week_rows + 1; // +1 for weekday header

    let col_w = grid_rect.w / 7.0;
    let raw_row_h = grid_rect.h / total_rows as f32;
    let row_h = if ctx.size == WidgetSize::Large {
        raw_row_h.min(col_w * 0.72)
    } else {
        raw_row_h
    };
    let cell_scale = col_w.min(row_h);
    let header_fs = (cell_scale * 0.56).clamp(9.5, 14.5);
    let day_fs = (cell_scale * 0.58).clamp(9.5, 15.0);

    let primary_is_light = crate::contrast::relative_luminance(ctx.pal.primary) > 0.45;
    let sunday_red = if primary_is_light {
        crate::config::RgbaColor::new(0xF8, 0x71, 0x71, 0.94)
    } else {
        crate::config::RgbaColor::new(0xC8, 0x1E, 0x1E, 0.96)
    };
    let sunday_today_red = if primary_is_light {
        crate::config::RgbaColor::new(0xFF, 0x5A, 0x5F, 1.0)
    } else {
        crate::config::RgbaColor::new(0xB9, 0x1C, 0x1C, 1.0)
    };

    let labels = if is_english(ctx) {
        ["S", "M", "T", "W", "T", "F", "S"]
    } else {
        ["M", "S", "S", "R", "K", "J", "S"]
    };
    let header_box_h = (header_fs * 1.35).min(row_h);
    for (i, lbl) in labels.iter().enumerate() {
        let x = grid_rect.x + i as f32 * col_w;
        let y = grid_rect.y + (row_h - header_fs * 1.25) * 0.5;
        nodes.push(text_node(
            RectF::new(x, y, col_w, header_box_h),
            *lbl,
            header_fs,
            700,
            if i == 0 {
                sunday_red
            } else {
                ctx.pal.secondary
            },
            TextAlign::Center,
            false,
        ));
    }

    let dim_day = ctx
        .pal
        .primary
        .with_alpha((ctx.pal.primary.a * 0.72).clamp(0.0, 1.0));
    for d in 1..=total_days {
        let slot_idx = first_dow + (d - 1);
        let col = slot_idx % 7;
        let row = 1 + slot_idx / 7;
        let cx = grid_rect.x + col as f32 * col_w;
        let cy = grid_rect.y + row as f32 * row_h;

        let is_today = today_opt == Some(d);
        let is_sunday = col == 0;
        let cur_fs = if is_today { day_fs + 1.4 } else { day_fs };
        let day_box_h = (cur_fs * 1.35).min(row_h);
        let text_y = cy + (row_h - cur_fs * 1.25) * 0.46;
        let day_color = if is_today && is_sunday {
            sunday_today_red
        } else if is_today {
            ctx.pal.accent
        } else if is_sunday {
            sunday_red
        } else {
            dim_day
        };
        nodes.push(text_node(
            RectF::new(cx, text_y, col_w, day_box_h),
            format!("{}", d),
            cur_fs,
            if is_today { 900 } else if is_sunday { 600 } else { 400 },
            day_color,
            TextAlign::Center,
            true,
        ));

        if mark_events
            && !is_today
            && (!ctx.hub.frontend.events.is_empty() || !ctx.hub.ical_calendar.events.is_empty())
        {
            let full_key = format!("{:04}-{:02}-{:02}", year, month, d);
            let has_ev = ctx
                .hub
                .frontend
                .events
                .iter()
                .chain(ctx.hub.ical_calendar.events.iter())
                .any(|ev| ev.date_key.as_deref() == Some(full_key.as_str()));
            if has_ev {
                nodes.push(SceneNode::RoundedRect {
                    rect: RectF::new(cx + col_w * 0.5 - 1.5, cy + row_h - 3.5, 3.0, 3.0),
                    radius: 1.5,
                    smoothing: 0.0,
                    fill: Some(ctx.pal.accent),
                    stroke: None,
                    interactive_action: None,
                });
            }
        }
    }
}

fn format_agenda_time(ev: &AgendaItem, today_key: &str, en: bool) -> String {
    let base_time = if ev.time == "all_day" {
        if en { "All day" } else { "Seharian" }.to_string()
    } else {
        ev.time.clone()
    };
    if let Some(dk) = ev.date_key.as_deref() {
        if dk > today_key {
            let mut parts = dk.split('-');
            if let (Some(_y), Some(m_s), Some(d_s)) = (parts.next(), parts.next(), parts.next()) {
                if let (Ok(m), Ok(d)) = (m_s.parse::<u32>(), d_s.parse::<u32>()) {
                    return format!("{} {} . {}", d, localized_short_month_name(m, en), base_time);
                }
            }
        }
    }
    base_time
}

fn merged_calendar_agenda(
    ctx: &WidgetBuildCtx<'_>,
    view_year: i32,
    view_month: u32,
    today_ymd: (i32, u32, u32),
    viewing_current_month: bool,
    en: bool,
) -> Vec<AgendaItem> {
    let today_key = format!("{:04}-{:02}-{:02}", today_ymd.0, today_ymd.1, today_ymd.2);
    let month_prefix = format!("{:04}-{:02}-", view_year, view_month);
    let mut rows: Vec<(String, String, AgendaItem)> = Vec::new();

    for ev in ctx
        .hub
        .frontend
        .events
        .iter()
        .chain(ctx.hub.ical_calendar.events.iter())
    {
        let dk = ev
            .date_key
            .as_deref()
            .filter(|k| !k.trim().is_empty())
            .unwrap_or(&today_key)
            .to_string();
        if viewing_current_month {
            if dk < today_key {
                continue;
            }
        } else if !dk.starts_with(&month_prefix) {
            continue;
        }
        let sort_t = if ev.time == "all_day" {
            "00:00".to_string()
        } else {
            ev.time.clone()
        };
        let mut item = ev.clone();
        item.time = format_agenda_time(ev, &today_key, en);
        rows.push((dk, sort_t, item));
    }

    rows.sort_by(|a, b| a.0.cmp(&b.0).then_with(|| a.1.cmp(&b.1)));
    rows.into_iter().map(|(_, _, item)| item).collect()
}

fn push_agenda_cards(
    ctx: &WidgetBuildCtx<'_>,
    nodes: &mut Vec<SceneNode>,
    area: RectF,
    events: &[AgendaItem],
    max_items: usize,
    compact_rows: bool,
    viewing_current: bool,
    en: bool,
) {
    if events.is_empty() {
        nodes.push(text_node(
            RectF::new(area.x, area.y + 8.0, area.w, 36.0),
            if viewing_current {
                if en {
                    "No events. Tap to add in Gili."
                } else {
                    "Agenda kosong. Ketuk untuk menambah di Gili."
                }
            } else if en {
                "No events in this month."
            } else {
                "Belum ada agenda di bulan ini."
            },
            11.5,
            400,
            ctx.pal.secondary,
            TextAlign::Left,
            false,
        ));
        return;
    }

    let row_h = if compact_rows { 24.0_f32 } else { 30.0_f32 };
    let row_gap = if compact_rows { 3.5_f32 } else { 4.0_f32 };
    let stride = row_h + row_gap;
    let pill_stroke = ctx.pal.inner_border.map(|b| (b.with_alpha(b.a * 0.55), 0.7));
    let mut rendered = 0usize;

    for (i, ev) in events.iter().take(max_items).enumerate() {
        let y = area.y + i as f32 * stride;
        let reserve_more = if events.len() > i + 1 { 15.0 } else { 0.0 };
        if y + row_h + reserve_more > area.y + area.h {
            break;
        }
        nodes.push(SceneNode::RoundedRect {
            rect: RectF::new(area.x, y, area.w, row_h),
            radius: if compact_rows { 8.0 } else { 10.0 },
            smoothing: 0.60,
            fill: Some(ctx.pal.surface_chip),
            stroke: pill_stroke,
            interactive_action: None,
        });
        nodes.push(SceneNode::Line {
            x1: area.x + 6.5,
            y1: y + 5.0,
            x2: area.x + 6.5,
            y2: y + row_h - 5.0,
            color: ctx.pal.accent,
            width: 2.3,
        });
        if compact_rows {
            let time_w = (area.w * 0.36).clamp(44.0, 74.0);
            nodes.push(crate::widgets::text_node_line(
                RectF::new(area.x + 12.5, y + 4.5, (area.w - time_w - 18.0).max(30.0), 15.0),
                &ev.title,
                10.8,
                600,
                ctx.pal.primary,
                TextAlign::Left,
                false,
            ));
            nodes.push(crate::widgets::text_node_line(
                RectF::new(area.x + area.w - time_w - 6.0, y + 5.0, time_w, 14.0),
                &ev.time,
                9.2,
                500,
                ctx.pal.secondary,
                TextAlign::Right,
                true,
            ));
        } else {
            nodes.push(crate::widgets::text_node_line(
                RectF::new(area.x + 14.0, y + 2.0, area.w - 20.0, 15.0),
                &ev.title,
                11.8,
                600,
                ctx.pal.primary,
                TextAlign::Left,
                false,
            ));
            nodes.push(crate::widgets::text_node_line(
                RectF::new(area.x + 14.0, y + 16.0, area.w - 20.0, 13.0),
                &ev.time,
                9.8,
                500,
                ctx.pal.secondary,
                TextAlign::Left,
                true,
            ));
        }
        rendered += 1;
    }

    if events.len() > rendered {
        let more_y = (area.y + rendered as f32 * stride).min(area.y + area.h - 14.0);
        let rem = events.len() - rendered;
        nodes.push(crate::widgets::text_node_line(
            RectF::new(area.x + 2.0, more_y, area.w - 4.0, 14.0),
            if en {
                format!("+{rem} more events")
            } else {
                format!("+{rem} agenda lainnya")
            },
            9.5,
            600,
            ctx.pal.accent,
            TextAlign::Left,
            false,
        ));
    }
}

/// 1. Kalender multi-tipe (Bulan Minimalis, Bulan + Judul, Tanggal Fokus, Tanggal + Agenda)
///    Mendukung navigasi bulan (< >) dan 3 tingkat detail (compact / standard / detailed).
pub fn build_calendar_agenda(ctx: &WidgetBuildCtx<'_>) -> Vec<SceneNode> {
    let inner = ctx.frame.inset(16.0);
    let (year, month, day, _, _, _, dow) = local_datetime_parts();
    let en_lang = is_english(ctx);
    let style = ctx
        .instance
        .settings
        .get("calendar_style")
        .and_then(|v| v.as_str())
        .unwrap_or("bulan_minimal");
    let detail = ctx
        .instance
        .settings
        .get("calendar_detail")
        .and_then(|v| v.as_str())
        .unwrap_or("standard");
    let is_compact_detail = detail == "compact";
    let is_detailed = detail == "detailed";

    let month_offset = ctx
        .hub
        .calendar_month_offsets
        .get(&ctx.instance.instance_id)
        .copied()
        .unwrap_or(0)
        .clamp(-12, 12);
    let (view_year, view_month) = shift_year_month(year, month, month_offset);
    let viewing_current = month_offset == 0;
    let today_opt = if viewing_current { Some(day) } else { None };
    let events = merged_calendar_agenda(
        ctx,
        view_year,
        view_month,
        (year, month, day),
        viewing_current,
        en_lang,
    );
    let show_dots = !is_compact_detail;
    let is_sunday_today = dow == 0;
    let sunday_red = if crate::contrast::relative_luminance(ctx.pal.primary) > 0.45 {
        crate::config::RgbaColor::new(0xF8, 0x71, 0x71, 1.0)
    } else {
        crate::config::RgbaColor::new(0xC8, 0x1E, 0x1E, 1.0)
    };
    let mut nodes = Vec::new();
    let slot_id = &ctx.instance.instance_id;

    match style {
        "bulan_minimal" => {
            if ctx.size == WidgetSize::Medium {
                let left_w = (inner.w * 0.34).clamp(74.0, 108.0);
                nodes.push(text_node(
                    RectF::new(inner.x, inner.y + 4.0, left_w, 16.0),
                    localized_day_name(dow, en_lang).to_uppercase(),
                    10.5,
                    600,
                    if is_sunday_today {
                        sunday_red
                    } else {
                        ctx.pal.secondary
                    },
                    TextAlign::Left,
                    false,
                ));
                nodes.push(text_node(
                    RectF::new(inner.x, inner.y + 18.0, left_w, 46.0),
                    format!("{}", day),
                    38.0,
                    700,
                    if is_sunday_today {
                        sunday_red
                    } else {
                        ctx.pal.primary
                    },
                    TextAlign::Left,
                    true,
                ));
                nodes.push(SceneNode::RoundedRect {
                    rect: RectF::new(inner.x, inner.y + 64.0, left_w, 20.0),
                    radius: 5.0,
                    smoothing: 0.2,
                    fill: None,
                    stroke: None,
                    interactive_action: (!viewing_current)
                        .then(|| format!("cal_month_today:{slot_id}")),
                });
                nodes.push(text_node(
                    RectF::new(inner.x, inner.y + 66.0, left_w, 18.0),
                    if viewing_current {
                        localized_month_name(view_month, en_lang).to_string()
                    } else {
                        format!("{} {}", localized_short_month_name(view_month, en_lang), view_year)
                    },
                    11.5,
                    600,
                    if viewing_current { ctx.pal.secondary } else { ctx.pal.accent },
                    TextAlign::Left,
                    false,
                ));
                if is_detailed {
                    nodes.push(text_node(
                        RectF::new(inner.x, inner.y + 85.0, left_w, 15.0),
                        if en_lang {
                            format!("{} events", events.len())
                        } else {
                            format!("{} agenda", events.len())
                        },
                        9.8,
                        600,
                        ctx.pal.accent,
                        TextAlign::Left,
                        true,
                    ));
                }
                push_month_nav_buttons(ctx, &mut nodes, inner.x + 42.0, inner.y + inner.h - 20.0, 18.0, slot_id);
                let grid_x = inner.x + left_w + 6.0;
                let grid_rect = RectF::new(grid_x, inner.y, inner.w - left_w - 6.0, inner.h);
                push_month_grid_nodes(ctx, &mut nodes, grid_rect, view_year, view_month, today_opt, show_dots);
            } else {
                let grid_pad = if ctx.size == WidgetSize::Large { 6.0 } else { 0.0 };
                let grid_h = if ctx.size == WidgetSize::Large && is_detailed {
                    inner.h * 0.60
                } else {
                    inner.h
                };
                push_month_grid_nodes(
                    ctx,
                    &mut nodes,
                    RectF::new(inner.x + grid_pad, inner.y + grid_pad, inner.w - grid_pad * 2.0, grid_h - grid_pad),
                    view_year,
                    view_month,
                    today_opt,
                    show_dots,
                );
                if ctx.size == WidgetSize::Large && is_detailed {
                    let ag_top = inner.y + grid_h + 6.0;
                    push_agenda_cards(
                        ctx,
                        &mut nodes,
                        RectF::new(inner.x, ag_top, inner.w, (inner.y + inner.h - ag_top).max(28.0)),
                        &events,
                        4,
                        true,
                        viewing_current,
                        en_lang,
                    );
                }
            }
        }
        "bulan_header" => {
            let head_h = if inner.h < 120.0 { 18.0 } else { 22.0 };
            let nav_reserve = if ctx.size == WidgetSize::Small { 42.0 } else { 46.0 };
            let title_rc = RectF::new(inner.x + 2.0, inner.y, (inner.w - nav_reserve - 4.0).max(50.0), head_h);
            if !viewing_current {
                nodes.push(SceneNode::RoundedRect {
                    rect: title_rc,
                    radius: 5.0,
                    smoothing: 0.2,
                    fill: None,
                    stroke: None,
                    interactive_action: Some(format!("cal_month_today:{slot_id}")),
                });
            }
            nodes.push(text_node(
                title_rc,
                format!("{} {}", localized_month_name(view_month, en_lang), view_year),
                if ctx.size == WidgetSize::Large { 15.5 } else { 12.2 },
                700,
                if viewing_current { ctx.pal.primary } else { ctx.pal.accent },
                TextAlign::Left,
                false,
            ));
            push_month_nav_buttons(ctx, &mut nodes, inner.x + inner.w, inner.y, head_h, slot_id);

            let body_top = inner.y + head_h + 3.0;
            let body_h = (inner.h - head_h - 3.0).max(40.0);
            if is_detailed && ctx.size == WidgetSize::Medium {
                let grid_w = inner.w * 0.52;
                push_month_grid_nodes(
                    ctx,
                    &mut nodes,
                    RectF::new(inner.x, body_top, grid_w, body_h),
                    view_year,
                    view_month,
                    today_opt,
                    true,
                );
                let ag_x = inner.x + grid_w + 8.0;
                push_agenda_cards(
                    ctx,
                    &mut nodes,
                    RectF::new(ag_x, body_top + 2.0, (inner.w - grid_w - 8.0).max(60.0), body_h - 2.0),
                    &events,
                    4,
                    true,
                    viewing_current,
                    en_lang,
                );
            } else if is_detailed && ctx.size == WidgetSize::Large {
                let grid_h = body_h * 0.58;
                push_month_grid_nodes(
                    ctx,
                    &mut nodes,
                    RectF::new(inner.x, body_top, inner.w, grid_h),
                    view_year,
                    view_month,
                    today_opt,
                    true,
                );
                let ag_top = body_top + grid_h + 6.0;
                push_agenda_cards(
                    ctx,
                    &mut nodes,
                    RectF::new(inner.x, ag_top, inner.w, (body_top + body_h - ag_top).max(30.0)),
                    &events,
                    5,
                    true,
                    viewing_current,
                    en_lang,
                );
            } else {
                push_month_grid_nodes(
                    ctx,
                    &mut nodes,
                    RectF::new(inner.x, body_top, inner.w, body_h),
                    view_year,
                    view_month,
                    today_opt,
                    show_dots,
                );
            }
        }
        "tanggal_fokus" => {
            let big_num_fs = if ctx.size == WidgetSize::Large {
                92.0
            } else if inner.h < 120.0 {
                44.0
            } else {
                54.0
            };
            nodes.push(text_node(
                RectF::new(inner.x, inner.y + 4.0, inner.w, 18.0),
                localized_day_name(dow, en_lang).to_uppercase(),
                12.0,
                600,
                if is_sunday_today {
                    sunday_red
                } else {
                    ctx.pal.secondary
                },
                TextAlign::Center,
                false,
            ));
            nodes.push(text_node(
                RectF::new(inner.x, inner.y + 22.0, inner.w, big_num_fs * 1.1),
                format!("{}", day),
                big_num_fs,
                700,
                if is_sunday_today {
                    sunday_red
                } else {
                    ctx.pal.primary
                },
                TextAlign::Center,
                true,
            ));
            let footer_text = if is_detailed && !events.is_empty() {
                format!(
                    "{} {} . {}",
                    localized_short_month_name(month, en_lang),
                    year,
                    events[0].title
                )
            } else {
                format!("{} {}", localized_month_name(month, en_lang), year)
            };
            nodes.push(crate::widgets::text_node_line(
                RectF::new(inner.x, inner.y + inner.h - 20.0, inner.w, 18.0),
                footer_text,
                12.0,
                500,
                ctx.pal.secondary,
                TextAlign::Center,
                false,
            ));
        }
        _ => {
            let header_w = if ctx.size == WidgetSize::Small {
                inner.w
            } else {
                inner.w * 0.40
            };
            // "tanggal_agenda": Tanggal & daftar agenda dari modul Kalender + Google iCal
            nodes.push(crate::widgets::text_node_line(
                RectF::new(inner.x, inner.y, header_w, 16.0),
                if viewing_current {
                    format!(
                        "{}, {}",
                        localized_day_name(dow, en_lang).to_uppercase(),
                        localized_month_name(month, en_lang).to_uppercase()
                    )
                } else {
                    format!(
                        "{} {}",
                        localized_month_name(view_month, en_lang).to_uppercase(),
                        view_year
                    )
                },
                11.0,
                600,
                if !viewing_current {
                    ctx.pal.accent
                } else if is_sunday_today {
                    sunday_red
                } else {
                    ctx.pal.secondary
                },
                TextAlign::Left,
                false,
            ));
            if viewing_current {
                nodes.push(text_node(
                    RectF::new(inner.x, inner.y + 15.0, 72.0, 44.0),
                    format!("{}", day),
                    if inner.h < 120.0 { 32.0 } else { 38.0 },
                    700,
                    if is_sunday_today {
                        sunday_red
                    } else {
                        ctx.pal.primary
                    },
                    TextAlign::Left,
                    true,
                ));
            } else {
                let back_rc = RectF::new(inner.x, inner.y + 18.0, header_w.min(96.0), 22.0);
                nodes.push(SceneNode::RoundedRect {
                    rect: back_rc,
                    radius: 8.0,
                    smoothing: 0.4,
                    fill: Some(ctx.pal.surface_chip),
                    stroke: None,
                    interactive_action: Some(format!("cal_month_today:{slot_id}")),
                });
                nodes.push(text_node(
                    back_rc,
                    if en_lang { "Today" } else { "Hari ini" },
                    10.5,
                    600,
                    ctx.pal.accent,
                    TextAlign::Center,
                    false,
                ));
            }

            match ctx.size {
                WidgetSize::Small => {
                    if let Some(ev) = events.first() {
                        if is_detailed && events.len() > 1 {
                            nodes.push(crate::widgets::text_node_line(
                                RectF::new(inner.x, inner.y + inner.h - 46.0, inner.w, 14.0),
                                format!("{} . +{}", ev.time, events.len() - 1),
                                10.2,
                                600,
                                ctx.pal.accent,
                                TextAlign::Left,
                                true,
                            ));
                            nodes.push(crate::widgets::text_node_line(
                                RectF::new(inner.x, inner.y + inner.h - 32.0, inner.w, 16.0),
                                &ev.title,
                                11.8,
                                600,
                                ctx.pal.primary,
                                TextAlign::Left,
                                false,
                            ));
                            nodes.push(crate::widgets::text_node_line(
                                RectF::new(inner.x, inner.y + inner.h - 16.0, inner.w, 15.0),
                                &events[1].title,
                                10.5,
                                500,
                                ctx.pal.secondary,
                                TextAlign::Left,
                                false,
                            ));
                        } else {
                            nodes.push(crate::widgets::text_node_line(
                                RectF::new(inner.x, inner.y + inner.h - 38.0, inner.w, 16.0),
                                &ev.time,
                                11.0,
                                600,
                                ctx.pal.secondary,
                                TextAlign::Left,
                                true,
                            ));
                            nodes.push(crate::widgets::text_node_line(
                                RectF::new(inner.x, inner.y + inner.h - 22.0, inner.w, 20.0),
                                &ev.title,
                                12.5,
                                600,
                                ctx.pal.primary,
                                TextAlign::Left,
                                false,
                            ));
                        }
                    } else {
                        nodes.push(text_node(
                            RectF::new(inner.x, inner.y + inner.h - 28.0, inner.w, 26.0),
                            if en_lang {
                                "No events today"
                            } else {
                                "Tidak ada agenda hari ini"
                            },
                            11.5,
                            400,
                            ctx.pal.secondary,
                            TextAlign::Left,
                            false,
                        ));
                    }
                }
                WidgetSize::Medium | WidgetSize::Large => {
                    let right_x = inner.x + inner.w * 0.42;
                    let right_w = inner.w * 0.58;
                    if viewing_current {
                        nodes.push(crate::widgets::text_node_line(
                            RectF::new(inner.x, inner.y + 56.0, inner.w * 0.38, 18.0),
                            format!("{} {}", localized_month_name(view_month, en_lang), view_year),
                            11.5,
                            500,
                            ctx.pal.secondary,
                            TextAlign::Left,
                            false,
                        ));
                    }
                    let nav_y = if ctx.size == WidgetSize::Large {
                        inner.y + 76.0
                    } else {
                        inner.y + inner.h - 20.0
                    };
                    push_month_nav_buttons(ctx, &mut nodes, inner.x + 42.0, nav_y, 18.0, slot_id);
                    if is_detailed {
                        nodes.push(text_node(
                            RectF::new(inner.x + 48.0, nav_y + 1.0, (right_x - inner.x - 54.0).max(40.0), 16.0),
                            if en_lang {
                                format!("{} total", events.len())
                            } else {
                                format!("{} agenda", events.len())
                            },
                            9.6,
                            600,
                            ctx.pal.accent,
                            TextAlign::Left,
                            true,
                        ));
                    }

                    let max_items = match (ctx.size, is_compact_detail, is_detailed) {
                        (WidgetSize::Large, true, _) => 4,
                        (WidgetSize::Large, _, true) => 8,
                        (WidgetSize::Large, _, _) => 6,
                        (_, true, _) => 2,
                        (_, _, true) => 4,
                        _ => 3,
                    };
                    push_agenda_cards(
                        ctx,
                        &mut nodes,
                        RectF::new(right_x, inner.y + 4.0, right_w, (inner.h - 4.0).max(40.0)),
                        &events,
                        max_items,
                        is_detailed,
                        viewing_current,
                        en_lang,
                    );

                    if ctx.size == WidgetSize::Large {
                        let max_left_w = (right_x - inner.x - 10.0).max(96.0);
                        let grid_rect = RectF::new(
                            inner.x,
                            inner.y + 100.0,
                            (inner.w * 0.39).min(max_left_w),
                            (inner.h - 102.0).max(96.0),
                        );
                        push_month_grid_nodes(ctx, &mut nodes, grid_rect, view_year, view_month, today_opt, show_dots);
                    }
                }
            }
        }
    }

    nodes
}

/// 2. Jadwal kuliah mingguan (M, L)
pub fn build_class_schedule(ctx: &WidgetBuildCtx<'_>) -> Vec<SceneNode> {
    let en = is_english(ctx);
    let classes = &ctx.hub.frontend.classes;
    if classes.is_empty() {
        return empty_state_nodes(
            ctx,
            if en { "Class Schedule" } else { "Jadwal Kuliah" },
            if en {
                "No courses registered in the Gili Schedule module yet."
            } else {
                "Belum ada mata kuliah terdaftar di modul Jadwal Gili."
            },
            if en { "Set Schedule" } else { "Atur Jadwal" },
            "open_class_schedule",
        );
    }
    let inner = ctx.frame.inset(14.0);
    let (_, _, _, _, _, _, dow) = local_datetime_parts();
    let mut nodes = vec![
        text_node(
            RectF::new(inner.x, inner.y, inner.w * 0.65, 20.0),
            if en { "Class Schedule" } else { "Jadwal Kuliah" },
            15.0,
            600,
            ctx.pal.primary,
            TextAlign::Left,
            false,
        ),
        text_node(
            RectF::new(
                inner.x + inner.w * 0.65,
                inner.y + 2.0,
                inner.w * 0.35,
                16.0,
            ),
            localized_day_name(dow, en),
            12.0,
            600,
            ctx.pal.accent,
            TextAlign::Right,
            false,
        ),
    ];

    let max_rows = if ctx.size == WidgetSize::Large { 6 } else { 3 };
    for (i, item) in classes.iter().take(max_rows).enumerate() {
        let y = inner.y + 28.0 + i as f32 * 36.0;
        if y + 30.0 > inner.y + inner.h {
            break;
        }
        nodes.push(SceneNode::RoundedRect {
            rect: RectF::new(inner.x, y, 56.0, 26.0),
            radius: 8.0,
            smoothing: 0.4,
            fill: Some(ctx.pal.surface_chip),
            stroke: None,
            interactive_action: None,
        });
        nodes.push(text_node(
            RectF::new(inner.x, y + 5.0, 56.0, 16.0),
            &item.time,
            11.0,
            700,
            ctx.pal.accent,
            TextAlign::Center,
            true,
        ));
        nodes.push(crate::widgets::text_node_line(
            RectF::new(inner.x + 64.0, y, (inner.w - 64.0).max(40.0), 16.0),
            &item.subject,
            13.0,
            600,
            ctx.pal.primary,
            TextAlign::Left,
            false,
        ));
        let day_tag = item
            .day
            .map(|d| format!("{} . ", localized_day_name(d as u32, en)))
            .unwrap_or_default();
        nodes.push(crate::widgets::text_node_line(
            RectF::new(inner.x + 64.0, y + 16.0, (inner.w - 64.0).max(40.0), 14.0),
            format!("{}{}", day_tag, item.room),
            11.0,
            400,
            ctx.pal.secondary,
            TextAlign::Left,
            false,
        ));
    }
    nodes
}

/// 3. Heatmap kebiasaan gaya GitHub (M, L)
pub fn build_habit_heatmap(ctx: &WidgetBuildCtx<'_>) -> Vec<SceneNode> {
    let en = is_english(ctx);
    let inner = ctx.frame.inset(14.0);
    let f = &ctx.hub.frontend;
    let title = if f.habit_title.is_empty() {
        if en {
            "Daily Habit"
        } else {
            "Kebiasaan Harian"
        }
    } else {
        &f.habit_title
    };

    let cols = if ctx.size == WidgetSize::Large {
        16
    } else {
        14
    };
    let rows = 7;
    let total_cells = cols * rows;

    // Map real recorded calendar dates onto the last `total_cells` days ending today so missed days stay blank
    let (ty, tm, td, _, _, _, _) = crate::widgets::local_datetime_parts();
    let today_serial = crate::providers::ical_provider::days_from_civil(ty, tm, td);
    let mut levels = vec![0u8; total_cells];
    for idx in 0..total_cells {
        let days_ago = (total_cells - 1 - idx) as i64;
        let (cy, cm, cd) = crate::providers::ical_provider::civil_from_days(today_serial - days_ago);
        let key = format!("{:04}-{:02}-{:02}", cy, cm, cd);
        if let Some(&val) = f.habit_history.get(&key) {
            levels[idx] = val.min(4) as u8;
        }
    }

    let show_start_cta = f.habit_history.is_empty() && f.habit_count == 0;
    let bottom_reserve = if show_start_cta { 56.0 } else { 46.0 };

    let mut nodes = vec![
        text_node(
            RectF::new(inner.x, inner.y, inner.w * 0.68, 20.0),
            title,
            15.0,
            600,
            ctx.pal.primary,
            TextAlign::Left,
            false,
        ),
        text_node(
            RectF::new(inner.x + inner.w * 0.68, inner.y, inner.w * 0.32, 20.0),
            if en {
                format!("{} days", f.habit_count)
            } else {
                format!("{} hari", f.habit_count)
            },
            13.0,
            700,
            ctx.pal.positive,
            TextAlign::Right,
            true,
        ),
        SceneNode::HeatmapGrid {
            rect: RectF::new(
                inner.x,
                inner.y + 28.0,
                inner.w,
                (inner.h - bottom_reserve).max(48.0),
            ),
            cols,
            rows,
            levels,
            base_color: ctx.pal.surface_chip,
            accent_color: ctx.pal.positive,
        },
        text_node(
            RectF::new(
                inner.x,
                inner.y + inner.h - 16.0,
                if show_start_cta {
                    (inner.w - 98.0).max(60.0)
                } else {
                    inner.w
                },
                16.0,
            ),
            if en {
                format!("{} days recorded in history", f.habit_history.len())
            } else {
                format!("{} hari tercatat di riwayat", f.habit_history.len())
            },
            11.0,
            400,
            ctx.pal.secondary,
            TextAlign::Left,
            true,
        ),
    ];

    if show_start_cta {
        nodes.extend(action_pill(
            RectF::new(
                inner.x + inner.w - 92.0,
                inner.y + inner.h - 24.0,
                92.0,
                24.0,
            ),
            if en { "Start Log" } else { "Mulai Catat" },
            ctx.pal.positive.with_alpha(0.24),
            ctx.pal.primary,
            "open_streak",
        ));
    }
    nodes
}

/// 4. Performa sistem: CPU per core, RAM, GPU, disk, jaringan (S, M, L)
pub fn build_system_performance(ctx: &WidgetBuildCtx<'_>) -> Vec<SceneNode> {
    let inner = ctx.frame.inset(16.0);
    let sys = &ctx.hub.system;
    let mut nodes = Vec::new();

    match ctx.size {
        WidgetSize::Small => {
            nodes.push(crate::widgets::text_node_line(
                RectF::new(inner.x, inner.y, inner.w, 16.0),
                "CPU & RAM",
                11.0,
                700,
                ctx.pal.secondary,
                TextAlign::Left,
                false,
            ));
            let cx = inner.x + inner.w * 0.5;
            let ring_r = (inner.h * 0.27).clamp(28.0, 35.0);
            let cy = inner.y + inner.h * 0.50;
            nodes.push(SceneNode::ProgressRing {
                cx,
                cy,
                radius: ring_r,
                stroke_width: 7.5,
                progress: sys.cpu_total_pct / 100.0,
                track_color: ctx.pal.surface_chip,
                fill_color: ctx.pal.accent,
            });
            nodes.push(crate::widgets::text_node_line(
                RectF::new(cx - 28.0, cy - 11.0, 56.0, 22.0),
                format!("{:.0}%", sys.cpu_total_pct),
                17.0,
                700,
                ctx.pal.primary,
                TextAlign::Center,
                true,
            ));
            nodes.push(crate::widgets::text_node_line(
                RectF::new(inner.x, inner.y + inner.h - 16.0, inner.w, 16.0),
                format!("RAM {:.1}/{:.0} GB", sys.ram_used_gb, sys.ram_total_gb),
                11.0,
                500,
                ctx.pal.secondary,
                TextAlign::Center,
                true,
            ));
        }
        WidgetSize::Medium | WidgetSize::Large => {
            let en = is_english(ctx);
            nodes.push(crate::widgets::text_node_line(
                RectF::new(inner.x, inner.y, inner.w * 0.52, 16.0),
                if en {
                    "SYSTEM PERFORMANCE"
                } else {
                    "PERFORMA SISTEM"
                },
                10.5,
                700,
                ctx.pal.secondary,
                TextAlign::Left,
                false,
            ));
            nodes.push(crate::widgets::text_node_line(
                RectF::new(inner.x + inner.w * 0.52, inner.y, inner.w * 0.48, 16.0),
                format!("RAM {:.1}/{:.0} GB", sys.ram_used_gb, sys.ram_total_gb),
                10.5,
                600,
                ctx.pal.secondary,
                TextAlign::Right,
                true,
            ));

            let area_y = inner.y + 20.0;
            let ring_r = if inner.h < 108.0 { 22.0 } else { 25.0 };
            let cy = area_y + ring_r + 2.0;
            let cx1 = inner.x + ring_r + 2.0;
            let cx2 = cx1 + ring_r * 2.0 + 12.0;

            nodes.push(SceneNode::ProgressRing {
                cx: cx1,
                cy,
                radius: ring_r,
                stroke_width: 6.0,
                progress: sys.cpu_total_pct / 100.0,
                track_color: ctx.pal.surface_chip,
                fill_color: ctx.pal.accent,
            });
            nodes.push(crate::widgets::text_node_line(
                RectF::new(cx1 - ring_r + 4.0, cy - 9.0, (ring_r - 4.0) * 2.0, 18.0),
                format!("{:.0}%", sys.cpu_total_pct),
                13.5,
                700,
                ctx.pal.primary,
                TextAlign::Center,
                true,
            ));
            nodes.push(crate::widgets::text_node_line(
                RectF::new(cx1 - ring_r, cy + ring_r + 3.0, ring_r * 2.0, 13.0),
                "CPU",
                9.5,
                600,
                ctx.pal.secondary,
                TextAlign::Center,
                false,
            ));

            nodes.push(SceneNode::ProgressRing {
                cx: cx2,
                cy,
                radius: ring_r,
                stroke_width: 6.0,
                progress: sys.ram_pct / 100.0,
                track_color: ctx.pal.surface_chip,
                fill_color: ctx.pal.positive,
            });
            nodes.push(crate::widgets::text_node_line(
                RectF::new(cx2 - ring_r + 4.0, cy - 9.0, (ring_r - 4.0) * 2.0, 18.0),
                format!("{:.0}%", sys.ram_pct),
                13.5,
                700,
                ctx.pal.primary,
                TextAlign::Center,
                true,
            ));
            nodes.push(crate::widgets::text_node_line(
                RectF::new(cx2 - ring_r, cy + ring_r + 3.0, ring_r * 2.0, 13.0),
                "RAM",
                9.5,
                600,
                ctx.pal.secondary,
                TextAlign::Center,
                false,
            ));

            // Real per-core CPU bars
            let core_vals: Vec<f32> = if sys.cpu_cores_pct.is_empty() {
                vec![sys.cpu_total_pct / 100.0]
            } else {
                sys.cpu_cores_pct
                    .iter()
                    .take(16)
                    .map(|p| (p / 100.0).clamp(0.05, 1.0))
                    .collect()
            };
            let bars_x = cx2 + ring_r + 14.0;
            let bars_w = (inner.x + inner.w - bars_x).max(40.0);
            nodes.push(SceneNode::BarChart {
                rect: RectF::new(bars_x, area_y + 4.0, bars_w, ring_r * 2.0 - 2.0),
                values: core_vals,
                colors: vec![ctx.pal.accent],
                gap: 3.0,
            });

            // GPU & Network summary (uses System Monitor unit, independent from Weather unit)
            let is_f = crate::widgets::is_system_fahrenheit(ctx);
            let gpu_label = match (sys.gpu_pct, sys.gpu_temp_c) {
                (Some(p), Some(t)) => format!(
                    "GPU {}% · {}",
                    p,
                    crate::widgets::format_temp_with_unit(t as f32, is_f)
                ),
                (Some(p), None) => format!("GPU {}%", p),
                _ => sys
                    .gpu_name
                    .as_deref()
                    .map(|raw| {
                        let cleaned = raw
                            .replace("(R)", "")
                            .replace("(TM)", "")
                            .replace("Graphics", "")
                            .split_whitespace()
                            .collect::<Vec<_>>()
                            .join(" ");
                        if cleaned.is_empty() {
                            if en { "Active GPU" } else { "GPU aktif" }.to_string()
                        } else {
                            cleaned
                        }
                    })
                    .unwrap_or_else(|| if en { "Active GPU" } else { "GPU aktif" }.to_string()),
            };
            let footer_y = if ctx.size == WidgetSize::Large {
                cy + ring_r + 24.0
            } else {
                inner.y + inner.h - 15.0
            };
            nodes.push(crate::widgets::text_node_line(
                RectF::new(inner.x, footer_y, inner.w * 0.46, 15.0),
                gpu_label,
                11.0,
                600,
                ctx.pal.primary,
                TextAlign::Left,
                true,
            ));
            nodes.push(crate::widgets::text_node_line(
                RectF::new(inner.x + inner.w * 0.48, footer_y, inner.w * 0.52, 15.0),
                format!("D {:.1}  U {:.1} Mbps", sys.net_down_mbps, sys.net_up_mbps),
                11.0,
                500,
                ctx.pal.secondary,
                TextAlign::Right,
                true,
            ));

            if ctx.size == WidgetSize::Large {
                let mut dy = footer_y + 26.0;
                nodes.push(crate::widgets::text_node_line(
                    RectF::new(inner.x, dy, inner.w, 16.0),
                    if en {
                        "DISK STORAGE"
                    } else {
                        "PENYIMPANAN DISK"
                    },
                    10.5,
                    700,
                    ctx.pal.secondary,
                    TextAlign::Left,
                    false,
                ));
                dy += 20.0;
                for d in sys.disks.iter().take(4) {
                    nodes.push(crate::widgets::text_node_line(
                        RectF::new(inner.x, dy, inner.w, 15.0),
                        format!(
                            "{}  {:.0} / {:.0} GB ({:.0}%)",
                            d.mount, d.used_gb, d.total_gb, d.usage_pct
                        ),
                        12.0,
                        500,
                        ctx.pal.primary,
                        TextAlign::Left,
                        true,
                    ));
                    nodes.push(SceneNode::ProgressBar {
                        rect: RectF::new(inner.x, dy + 17.0, inner.w, 5.0),
                        progress: d.usage_pct / 100.0,
                        track_color: ctx.pal.surface_chip,
                        fill_color: if d.usage_pct > 85.0 {
                            ctx.pal.danger
                        } else {
                            ctx.pal.accent
                        },
                        interactive_action: None,
                    });
                    dy += 32.0;
                }
            }
        }
    }
    nodes
}

/// 5. Now Playing + lirik penuh (S, M, L), memakai sumber lirik yang sama dengan mini player
pub fn build_now_playing(ctx: &WidgetBuildCtx<'_>) -> Vec<SceneNode> {
    let en = is_english(ctx);
    let m = &ctx.hub.media;
    if m.title.trim().is_empty() {
        return empty_state_nodes(
            ctx,
            "Now Playing",
            if en {
                "Play music on Spotify, browser, or any player to see lyrics here."
            } else {
                "Putar musik di Spotify, browser, atau pemutar lain untuk melihat lirik di sini."
            },
            if en { "Open Media" } else { "Buka Media" },
            "open_media",
        );
    }
    let inner = ctx.frame.inset(14.0);
    let art_src = m
        .thumbnail_path_or_data
        .as_deref()
        .map(str::trim)
        .filter(|s| !s.is_empty());
    let art_sz = match ctx.size {
        WidgetSize::Small => 40.0,
        WidgetSize::Medium => (inner.h * 0.44).clamp(46.0, 52.0),
        WidgetSize::Large => 56.0,
    };
    let art_rect = RectF::new(inner.x, inner.y, art_sz, art_sz);
    let art_radius = 14.0;
    let ctrl_reserved = if ctx.size == WidgetSize::Small { 28.0 } else { 86.0 };
    let text_x = inner.x + art_sz + 11.0;
    let text_w = (inner.x + inner.w - text_x - ctrl_reserved).max(24.0);

    let mut nodes = vec![SceneNode::RoundedRect {
        rect: art_rect,
        radius: art_radius,
        smoothing: 0.65,
        fill: Some(ctx.pal.surface_chip),
        stroke: ctx
            .pal
            .inner_border
            .map(|b| (b.with_alpha(b.a * 0.60), 0.75)),
        interactive_action: None,
    }];
    if let Some(src) = art_src {
        nodes.push(SceneNode::ImageRef {
            rect: art_rect,
            radius: art_radius,
            source_path: src.to_string(),
            interactive_action: None,
        });
    } else {
        nodes.push(SceneNode::IconGlyph {
            rect: RectF::new(
                art_rect.x + (art_sz - 18.0) * 0.5,
                art_rect.y + (art_sz - 18.0) * 0.5,
                18.0,
                18.0,
            ),
            glyph: "\u{E8D6}".into(),
            size: 16.0,
            color: ctx.pal.secondary,
            interactive_action: None,
        });
    }

    let ctrl_color = ctx
        .pal
        .primary
        .with_alpha((ctx.pal.primary.a * 0.92).clamp(0.0, 1.0));
    let btn_sz = 24.0;
    let btn_y = inner.y + ((art_sz - btn_sz) * 0.5).max(1.0);
    let push_ctrl_btn = |nodes: &mut Vec<SceneNode>, x: f32, glyph: &str, size: f32, act: &str| {
        nodes.push(SceneNode::RoundedRect {
            rect: RectF::new(x, btn_y, btn_sz, btn_sz),
            radius: btn_sz * 0.5,
            smoothing: 0.65,
            fill: Some(ctx.pal.surface_chip),
            stroke: ctx
                .pal
                .inner_border
                .map(|b| (b.with_alpha(b.a * 0.60), 0.7)),
            interactive_action: Some(act.to_string()),
        });
        nodes.push(SceneNode::IconGlyph {
            rect: RectF::new(x, btn_y, btn_sz, btn_sz),
            glyph: glyph.to_string(),
            size,
            color: ctrl_color,
            interactive_action: Some(act.to_string()),
        });
    };
    let play_glyph = if m.is_playing { "\u{E769}" } else { "\u{E768}" };
    if ctx.size == WidgetSize::Small {
        push_ctrl_btn(
            &mut nodes,
            inner.x + inner.w - btn_sz,
            play_glyph,
            11.0,
            "toggle_media_playback",
        );
    } else {
        let right_edge = inner.x + inner.w;
        push_ctrl_btn(&mut nodes, right_edge - 80.0, "\u{E892}", 10.5, "media_prev");
        push_ctrl_btn(
            &mut nodes,
            right_edge - 52.0,
            play_glyph,
            11.0,
            "toggle_media_playback",
        );
        push_ctrl_btn(&mut nodes, right_edge - 24.0, "\u{E893}", 10.5, "media_next");
    }

    let title_y = inner.y + ((art_sz - 34.0) * 0.5).max(1.0);
    nodes.push(crate::widgets::text_node_line(
        RectF::new(text_x, title_y, text_w, 18.0),
        &m.title,
        13.5,
        700,
        ctx.pal.primary,
        TextAlign::Left,
        false,
    ));
    nodes.push(crate::widgets::text_node_line(
        RectF::new(text_x, title_y + 18.0, text_w, 16.0),
        &m.artist,
        11.5,
        500,
        ctx.pal.secondary,
        TextAlign::Left,
        false,
    ));

    let progress = if m.duration_sec > 0.0 {
        (m.position_sec / m.duration_sec).clamp(0.0, 1.0) as f32
    } else {
        0.0
    };

    let bar_y = inner.y + inner.h - 5.0;
    let lyric_top = inner.y + art_sz + 7.0;
    let lyrics_avail_h = (bar_y - 6.0 - lyric_top).max(15.0);
    let lyric_text = if !m.active_lyric_line.is_empty() {
        m.active_lyric_line.clone()
    } else if m.lyrics_state == "loading" {
        if en {
            "Loading lyrics..."
        } else {
            "Memuat lirik..."
        }
        .to_string()
    } else {
        if en {
            "Lyrics unavailable for this track"
        } else {
            "Lirik tidak tersedia untuk lagu ini"
        }
        .to_string()
    };

    match ctx.size {
        WidgetSize::Small => {
            nodes.push(crate::widgets::text_node_line(
                RectF::new(inner.x, lyric_top, inner.w, lyrics_avail_h.min(20.0)),
                lyric_text,
                12.5,
                600,
                ctx.pal.primary,
                TextAlign::Left,
                false,
            ));
        }
        WidgetSize::Medium => {
            if lyrics_avail_h >= 42.0 && !m.next_lyric_line.is_empty() {
                nodes.push(crate::widgets::text_node_line(
                    RectF::new(inner.x, lyric_top, inner.w, 20.0),
                    lyric_text,
                    14.0,
                    700,
                    ctx.pal.primary,
                    TextAlign::Left,
                    false,
                ));
                nodes.push(crate::widgets::text_node_line(
                    RectF::new(
                        inner.x,
                        lyric_top + 21.0,
                        inner.w,
                        (bar_y - 6.0 - (lyric_top + 21.0)).max(15.0),
                    ),
                    &m.next_lyric_line,
                    12.0,
                    400,
                    ctx.pal.secondary,
                    TextAlign::Left,
                    false,
                ));
            } else {
                nodes.push(crate::widgets::text_node_line(
                    RectF::new(inner.x, lyric_top, inner.w, lyrics_avail_h.min(22.0)),
                    lyric_text,
                    14.0,
                    700,
                    ctx.pal.primary,
                    TextAlign::Left,
                    false,
                ));
            }
        }
        WidgetSize::Large => {
            if m.lyrics_lines.is_empty() {
                nodes.push(text_node(
                    RectF::new(inner.x, lyric_top + 6.0, inner.w, 40.0),
                    lyric_text,
                    14.5,
                    600,
                    ctx.pal.secondary,
                    TextAlign::Left,
                    false,
                ));
            } else {
                for (i, line) in m.lyrics_lines.iter().take(7).enumerate() {
                    let y = lyric_top + i as f32 * 28.0;
                    if y + 24.0 > bar_y - 4.0 {
                        break;
                    }
                    let is_active = line == &m.active_lyric_line;
                    nodes.push(text_node(
                        RectF::new(inner.x, y, inner.w, 24.0),
                        line,
                        if is_active { 14.5 } else { 12.5 },
                        if is_active { 700 } else { 400 },
                        if is_active {
                            ctx.pal.primary
                        } else {
                            ctx.pal.secondary
                        },
                        TextAlign::Left,
                        false,
                    ));
                }
            }
        }
    }

    nodes.push(SceneNode::ProgressBar {
        rect: RectF::new(inner.x, bar_y, inner.w, 4.5),
        progress,
        track_color: ctx.pal.surface_chip,
        fill_color: ctx.pal.accent,
        interactive_action: None,
    });
    nodes
}

fn weather_code_label(code: i32, en: bool) -> &'static str {
    if en {
        match code {
            0 => "Clear",
            1..=3 => "Cloudy",
            45 | 48 => "Foggy",
            51..=57 => "Drizzle",
            61..=67 | 80..=82 => "Rain",
            95..=99 => "Thunderstorm",
            _ => "Cloudy",
        }
    } else {
        match code {
            0 => "Cerah",
            1..=3 => "Berawan",
            45 | 48 => "Berkabut",
            51..=57 => "Gerimis",
            61..=67 | 80..=82 => "Hujan",
            95..=99 => "Badai Petir",
            _ => "Berawan",
        }
    }
}

fn weather_icon_accent(ctx: &WidgetBuildCtx<'_>, code: i32) -> crate::config::RgbaColor {
    if ctx.pal.is_monochrome {
        return match code {
            0..=2 | 95..=99 => ctx.pal.primary,
            _ => ctx.pal.primary.with_alpha((ctx.pal.primary.a * 0.85).clamp(0.0, 1.0)),
        };
    }
    match code {
        0..=2 | 95..=99 => ctx.pal.warning,
        51..=67 | 80..=82 => crate::config::RgbaColor::new(0x60, 0xA5, 0xFA, 1.0),
        _ => ctx.pal.secondary,
    }
}

/// 6. Cuaca: sekarang, per jam, 5 hari (S, M, L)
pub fn build_weather_forecast(ctx: &WidgetBuildCtx<'_>) -> Vec<SceneNode> {
    let en = is_english(ctx);
    let is_f = crate::widgets::is_fahrenheit(ctx);
    let w = &ctx.hub.weather;
    if !w.available {
        return empty_state_nodes(
            ctx,
            if en { "Weather" } else { "Cuaca" },
            w.error.as_deref().unwrap_or(if en {
                "Weather data not loaded. Check connection or set city."
            } else {
                "Data cuaca belum termuat. Periksa koneksi atau atur kota."
            }),
            if en { "Retry" } else { "Coba Lagi" },
            "refresh_weather",
        );
    }
    let inner = ctx.frame.inset(16.0);
    let left_col_w = if ctx.size == WidgetSize::Small {
        inner.w
    } else {
        100.0
    };
    let hero_temp = crate::widgets::format_temp_with_unit(w.current_temp_c, is_f);
    let hero_font_size = if ctx.size == WidgetSize::Small {
        38.0
    } else if hero_temp.chars().count() >= 5 {
        31.0
    } else {
        36.0
    };
    let mut nodes = vec![
        crate::widgets::text_node_line(
            RectF::new(inner.x, inner.y, inner.w - 30.0, 16.0),
            &w.location_name,
            12.5,
            600,
            ctx.pal.primary,
            TextAlign::Left,
            false,
        ),
        SceneNode::WeatherIcon {
            rect: RectF::new(inner.x + inner.w - 26.0, inner.y - 4.0, 26.0, 26.0),
            code: w.current_code,
            cloud_color: ctx.pal.primary,
            accent_color: weather_icon_accent(ctx, w.current_code),
        },
        crate::widgets::text_node_line(
            RectF::new(inner.x, inner.y + 15.0, left_col_w, 48.0),
            hero_temp,
            hero_font_size,
            300,
            ctx.pal.primary,
            TextAlign::Left,
            true,
        ),
        crate::widgets::text_node_line(
            RectF::new(inner.x, inner.y + 62.0, left_col_w, 16.0),
            weather_code_label(w.current_code, en),
            12.0,
            500,
            ctx.pal.secondary,
            TextAlign::Left,
            false,
        ),
    ];

    if let Some(today) = w.daily.first() {
        if inner.y + 78.0 + 14.0 <= inner.y + inner.h {
            let max_s = crate::widgets::format_temp_short(today.max_c, is_f);
            let min_s = crate::widgets::format_temp_short(today.min_c, is_f);
            nodes.push(crate::widgets::text_node_line(
                RectF::new(inner.x, inner.y + 78.0, left_col_w, 14.0),
                if en {
                    format!("H:{max_s} L:{min_s}")
                } else {
                    format!("T:{max_s} R:{min_s}")
                },
                10.5,
                600,
                ctx.pal.secondary,
                TextAlign::Left,
                true,
            ));
        }
    }

    if ctx.size != WidgetSize::Small && !w.hourly.is_empty() {
        let cols = w.hourly.len().min(5);
        let start_x = inner.x + 106.0;
        let col_w = (inner.w - 106.0).max(40.0) / cols as f32;
        for (i, pt) in w.hourly.iter().take(cols).enumerate() {
            let x = start_x + i as f32 * col_w;
            nodes.push(crate::widgets::text_node_line(
                RectF::new(x, inner.y + 20.0, col_w, 14.0),
                &pt.hour_label,
                10.0,
                500,
                ctx.pal.secondary,
                TextAlign::Center,
                true,
            ));
            nodes.push(SceneNode::WeatherIcon {
                rect: RectF::new(x + (col_w - 20.0) * 0.5, inner.y + 36.0, 20.0, 20.0),
                code: pt.code,
                cloud_color: ctx.pal.primary,
                accent_color: weather_icon_accent(ctx, pt.code),
            });
            nodes.push(crate::widgets::text_node_line(
                RectF::new(x, inner.y + 58.0, col_w, 17.0),
                crate::widgets::format_temp_short(pt.temp_c, is_f),
                13.0,
                700,
                ctx.pal.primary,
                TextAlign::Center,
                true,
            ));
        }
    }

    if ctx.size == WidgetSize::Large && !w.daily.is_empty() {
        let min_all = w
            .daily
            .iter()
            .take(5)
            .map(|d| d.min_c)
            .fold(f32::INFINITY, f32::min);
        let max_all = w
            .daily
            .iter()
            .take(5)
            .map(|d| d.max_c)
            .fold(f32::NEG_INFINITY, f32::max);
        let span = (max_all - min_all).max(1.0);
        let bar_col = if ctx.pal.is_monochrome {
            ctx.pal.accent
        } else {
            ctx.pal.warning
        };

        let mut y = inner.y + 104.0;
        nodes.push(crate::widgets::text_node_line(
            RectF::new(inner.x, y, inner.w, 16.0),
            if en {
                "5-DAY FORECAST"
            } else {
                "PRAKIRAAN 5 HARI"
            },
            10.5,
            700,
            ctx.pal.secondary,
            TextAlign::Left,
            false,
        ));
        y += 22.0;
        for d in w.daily.iter().take(5) {
            let hi_x = inner.x + inner.w - 32.0;
            let track_w = 54.0;
            let track_x = hi_x - 6.0 - track_w;
            let lo_x = track_x - 36.0;
            let day_w = (lo_x - inner.x - 26.0).max(52.0);
            nodes.push(crate::widgets::text_node_line(
                RectF::new(inner.x, y, day_w, 18.0),
                &d.day_label,
                12.5,
                600,
                ctx.pal.primary,
                TextAlign::Left,
                false,
            ));
            nodes.push(SceneNode::WeatherIcon {
                rect: RectF::new(inner.x + day_w + 2.0, y - 1.0, 20.0, 20.0),
                code: d.code,
                cloud_color: ctx.pal.primary,
                accent_color: weather_icon_accent(ctx, d.code),
            });
            nodes.push(crate::widgets::text_node_line(
                RectF::new(lo_x, y, 32.0, 18.0),
                crate::widgets::format_temp_short(d.min_c, is_f),
                12.0,
                500,
                ctx.pal.secondary,
                TextAlign::Right,
                true,
            ));
            nodes.push(SceneNode::RoundedRect {
                rect: RectF::new(track_x, y + 6.5, track_w, 5.0),
                radius: 2.5,
                smoothing: 0.5,
                fill: Some(ctx.pal.surface_chip),
                stroke: None,
                interactive_action: None,
            });
            let lo_frac = ((d.min_c - min_all) / span).clamp(0.0, 0.90);
            let hi_frac = ((d.max_c - min_all) / span).clamp(lo_frac + 0.10, 1.0);
            nodes.push(SceneNode::RoundedRect {
                rect: RectF::new(
                    track_x + lo_frac * track_w,
                    y + 6.5,
                    ((hi_frac - lo_frac) * track_w).max(6.0),
                    5.0,
                ),
                radius: 2.5,
                smoothing: 0.5,
                fill: Some(bar_col),
                stroke: None,
                interactive_action: None,
            });
            nodes.push(crate::widgets::text_node_line(
                RectF::new(hi_x, y, 32.0, 18.0),
                crate::widgets::format_temp_short(d.max_c, is_f),
                12.5,
                600,
                ctx.pal.primary,
                TextAlign::Right,
                true,
            ));
            y += 30.0;
        }
    }

    nodes
}

/// 7. To-do dengan grup (S, M, L)
pub fn build_todo_groups(ctx: &WidgetBuildCtx<'_>) -> Vec<SceneNode> {
    let en = is_english(ctx);
    let todos = &ctx.hub.frontend.todos;
    if todos.is_empty() {
        return empty_state_nodes(
            ctx,
            if en { "To-Do List" } else { "Daftar Tugas" },
            if en {
                "All tasks completed or no tasks added in Gili yet."
            } else {
                "Semua tugas selesai atau belum ada daftar tugas di Gili."
            },
            if en { "Add Task" } else { "Tambah Tugas" },
            "open_todo",
        );
    }
    let inner = ctx.frame.inset(16.0);
    let done = todos.iter().filter(|t| t.completed).count();
    let count_str = format!("{}/{}", done, todos.len());
    let mut nodes = vec![
        crate::widgets::text_node_line(
            RectF::new(inner.x, inner.y, inner.w - 50.0, 20.0),
            if en { "Tasks" } else { "Tugas" },
            15.0,
            700,
            ctx.pal.primary,
            TextAlign::Left,
            false,
        ),
        SceneNode::RoundedRect {
            rect: RectF::new(inner.x + inner.w - 44.0, inner.y, 44.0, 20.0),
            radius: 10.0,
            smoothing: 0.65,
            fill: Some(ctx.pal.surface_chip),
            stroke: None,
            interactive_action: None,
        },
        crate::widgets::text_node_line(
            RectF::new(inner.x + inner.w - 44.0, inner.y + 2.0, 44.0, 16.0),
            count_str,
            11.5,
            700,
            ctx.pal.accent,
            TextAlign::Center,
            true,
        ),
        SceneNode::Line {
            x1: inner.x,
            y1: inner.y + 24.0,
            x2: inner.x + inner.w,
            y2: inner.y + 24.0,
            color: ctx.pal.secondary.with_alpha(0.18),
            width: 0.75,
        },
    ];

    let max_rows = match ctx.size {
        WidgetSize::Small => 3,
        WidgetSize::Medium => 4,
        WidgetSize::Large => 9,
    };

    for (i, t) in todos.iter().take(max_rows).enumerate() {
        let y = inner.y + 30.0 + i as f32 * 25.0;
        if y + 20.0 > inner.y + inner.h {
            break;
        }
        let bullet = if t.completed { "✓" } else { "○" };
        let grp = t
            .group
            .as_deref()
            .map(|g| format!("[{}] ", g))
            .unwrap_or_default();
        nodes.push(crate::widgets::text_node_line(
            RectF::new(inner.x, y, inner.w, 20.0),
            format!("{} {}{}", bullet, grp, t.text),
            12.5,
            if t.completed { 400 } else { 500 },
            if t.completed {
                ctx.pal.secondary
            } else {
                ctx.pal.primary
            },
            TextAlign::Left,
            false,
        ));
    }

    nodes
}

/// 8. Drop Zone (S, M)
pub fn build_drop_zone(ctx: &WidgetBuildCtx<'_>) -> Vec<SceneNode> {
    let en = is_english(ctx);
    let inner = ctx.frame.inset(14.0);
    let files = &ctx.hub.frontend.shelf_files;
    if files.is_empty() {
        return empty_state_nodes(
            ctx,
            "Drop Zone",
            if en {
                "File shelf is empty. Drag files into Gili Drop Zone."
            } else {
                "Rak berkas sementara kosong. Seret berkas ke Drop Zone Gili."
            },
            if en { "Open Shelf" } else { "Buka Rak" },
            "open_shelf",
        );
    }

    let mut nodes = vec![
        crate::widgets::text_node_line(
            RectF::new(inner.x, inner.y, inner.w * 0.60, 20.0),
            "Drop Zone",
            13.5,
            600,
            ctx.pal.primary,
            TextAlign::Left,
            false,
        ),
        crate::widgets::text_node_line(
            RectF::new(
                inner.x + inner.w * 0.61,
                inner.y + 2.0,
                inner.w * 0.39,
                18.0,
            ),
            if en {
                format!("{} files", files.len())
            } else {
                format!("{} berkas", files.len())
            },
            10.5,
            500,
            ctx.pal.secondary,
            TextAlign::Right,
            true,
        ),
    ];

    for (i, f) in files.iter().take(3).enumerate() {
        let y = inner.y + 30.0 + i as f32 * 30.0;
        if y + 24.0 > inner.y + inner.h {
            break;
        }
        nodes.push(SceneNode::RoundedRect {
            rect: RectF::new(inner.x, y, inner.w, 24.0),
            radius: 8.0,
            smoothing: 0.4,
            fill: Some(ctx.pal.surface_chip),
            stroke: None,
            interactive_action: Some(format!("open_shelf_file:{}", f.id)),
        });
        nodes.push(crate::widgets::text_node_line(
            RectF::new(inner.x + 8.0, y + 4.0, (inner.w - 64.0).max(36.0), 16.0),
            &f.name,
            12.0,
            500,
            ctx.pal.primary,
            TextAlign::Left,
            false,
        ));
        nodes.push(crate::widgets::text_node_line(
            RectF::new(inner.x + inner.w - 56.0, y + 4.0, 48.0, 16.0),
            &f.size_formatted,
            10.5,
            400,
            ctx.pal.secondary,
            TextAlign::Right,
            true,
        ));
    }

    nodes
}
