use crate::controls::{paint_card, text_style, SettingsPalette};
use crate::icons::{draw_ui_icon, UiIcon};
use crate::model::{HitAction, IdleSlotSide, Language, SettingsHitMap, SettingsWindowState};
use gili_core::color::RgbaColor;
use gili_native_gfx::canvas::GfxCanvas;
use gili_native_gfx::geometry::{RectF, TextAlign};
use gili_notch::model::IdleSlotItem;

struct IdleOptionMeta {
    item: IdleSlotItem,
    label_id: &'static str,
    label_en: &'static str,
    icon: UiIcon,
    accent: RgbaColor,
    action_id: &'static str,
}

const IDLE_OPTIONS: [IdleOptionMeta; 15] = [
    IdleOptionMeta { item: IdleSlotItem::Battery, label_id: "Baterai", label_en: "Battery", icon: UiIcon::Battery, accent: RgbaColor::rgb(52, 211, 153), action_id: "idle:item:battery" },
    IdleOptionMeta { item: IdleSlotItem::Clock, label_id: "Jam", label_en: "Clock", icon: UiIcon::Clock, accent: RgbaColor::rgb(96, 165, 250), action_id: "idle:item:clock" },
    IdleOptionMeta { item: IdleSlotItem::Date, label_id: "Tanggal", label_en: "Date", icon: UiIcon::Layout, accent: RgbaColor::rgb(161, 161, 170), action_id: "idle:item:date" },
    IdleOptionMeta { item: IdleSlotItem::Cpu, label_id: "CPU", label_en: "CPU Usage", icon: UiIcon::Cpu, accent: RgbaColor::rgb(168, 85, 247), action_id: "idle:item:cpu" },
    IdleOptionMeta { item: IdleSlotItem::Ram, label_id: "RAM", label_en: "RAM", icon: UiIcon::MemoryStick, accent: RgbaColor::rgb(56, 189, 248), action_id: "idle:item:ram" },
    IdleOptionMeta { item: IdleSlotItem::Netspeed, label_id: "Net Speed", label_en: "Net Speed", icon: UiIcon::ArrowLeftRight, accent: RgbaColor::rgb(248, 113, 113), action_id: "idle:item:netspeed" },
    IdleOptionMeta { item: IdleSlotItem::Smart, label_id: "Smart", label_en: "Smart", icon: UiIcon::Layers, accent: RgbaColor::rgb(129, 140, 248), action_id: "idle:item:smart" },
    IdleOptionMeta { item: IdleSlotItem::Ping, label_id: "Ping", label_en: "Ping", icon: UiIcon::Activity, accent: RgbaColor::rgb(74, 222, 128), action_id: "idle:item:ping" },
    IdleOptionMeta { item: IdleSlotItem::Weather, label_id: "Cuaca", label_en: "Weather", icon: UiIcon::CloudSun, accent: RgbaColor::rgb(250, 204, 21), action_id: "idle:item:weather" },
    IdleOptionMeta { item: IdleSlotItem::Todo, label_id: "To-Do", label_en: "To-Do", icon: UiIcon::ListTodo, accent: RgbaColor::rgb(251, 191, 36), action_id: "idle:item:todo" },
    IdleOptionMeta { item: IdleSlotItem::Prayer, label_id: "Sholat", label_en: "Prayer", icon: UiIcon::Moon, accent: RgbaColor::rgb(52, 211, 153), action_id: "idle:item:prayer" },
    IdleOptionMeta { item: IdleSlotItem::Notifications, label_id: "Notifikasi", label_en: "Notifications", icon: UiIcon::Bell, accent: RgbaColor::rgb(129, 140, 248), action_id: "idle:item:notifications" },
    IdleOptionMeta { item: IdleSlotItem::Shelf, label_id: "Rak File", label_en: "File Shelf", icon: UiIcon::FolderDown, accent: RgbaColor::rgb(34, 211, 238), action_id: "idle:item:shelf" },
    IdleOptionMeta { item: IdleSlotItem::Fps, label_id: "FPS", label_en: "FPS", icon: UiIcon::Gauge, accent: RgbaColor::rgb(45, 212, 191), action_id: "idle:item:fps" },
    IdleOptionMeta { item: IdleSlotItem::None, label_id: "Kosong", label_en: "Empty", icon: UiIcon::Ban, accent: RgbaColor::rgb(113, 113, 122), action_id: "idle:item:none" },
];

fn item_meta(item: IdleSlotItem) -> &'static IdleOptionMeta {
    IDLE_OPTIONS.iter().find(|o| o.item == item).unwrap_or(&IDLE_OPTIONS[14])
}

fn slot_preview_text(item: IdleSlotItem, state: &SettingsWindowState, is_id: bool) -> String {
    let idle = &state.idle;
    match item {
        IdleSlotItem::Battery => format!("{}%", idle.battery_percent),
        IdleSlotItem::Clock => idle.clock_text.clone(),
        IdleSlotItem::Date => idle.date_text.clone(),
        IdleSlotItem::Cpu => format!("{}%", idle.cpu_pct),
        IdleSlotItem::Ram => format!("{}%", idle.ram_pct),
        IdleSlotItem::Netspeed => format!("{:.1}M", idle.net_down_mbps),
        IdleSlotItem::Smart => idle.date_text.clone(),
        IdleSlotItem::Ping => format!("{}ms", idle.ping_ms),
        IdleSlotItem::Weather => idle.weather_temp.clone(),
        IdleSlotItem::Todo => format!("{}", idle.todo_count),
        IdleSlotItem::Prayer => idle.prayer_label.clone(),
        IdleSlotItem::Notifications => format!("{}", idle.unread_notif_count),
        IdleSlotItem::Shelf => format!("{}", idle.shelf_count),
        IdleSlotItem::Fps => format!("{} FPS", idle.fps),
        IdleSlotItem::None => if is_id { "Kosong" } else { "Empty" }.into(),
    }
}

pub fn paint_idle_bar_tab(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    w: f32,
    state: &SettingsWindowState,
    pal: &SettingsPalette,
    hits: &mut SettingsHitMap,
) -> f32 {
    let is_id = state.language == Language::Id;
    let idle = &state.idle;
    let blue = RgbaColor::rgb(10, 132, 255);

    let card_h = 450.0;
    paint_card(canvas, RectF::new(x, y, w, card_h), pal);

    let px = x + 20.0;
    let pw = w - 40.0;
    let mut cy = y + 18.0;

    // 1. Header Row: LIVE PREVIEW + Swap Left <-> Right + Reset circular button
    let mut hdr = text_style(10.5, 700, pal.text_secondary);
    hdr.tracking_em = 0.06;
    canvas.draw_text(
        RectF::new(px, cy + 5.0, 140.0, 18.0),
        &if is_id { "PRATINJAU LANGSUNG" } else { "LIVE PREVIEW" },
        hdr,
    );

    let reset_r = RectF::new(px + pw - 28.0, cy, 28.0, 28.0);
    canvas.fill_rounded_rect(reset_r, 14.0, pal.control_bg);
    canvas.stroke_rounded_rect(reset_r, 14.0, pal.border, 1.0);
    draw_ui_icon(canvas, UiIcon::RotateCcw, reset_r.inset(7.5, 7.5), pal.text_secondary, 2.0);
    hits.push(reset_r, HitAction::ContentAction("idle:reset"), true);

    let swap_lbl = if is_id { "Tukar Kiri ↔ Kanan" } else { "Swap Left ↔ Right" };
    let swap_w = 134.0;
    let swap_r = RectF::new(reset_r.x - 8.0 - swap_w, cy, swap_w, 28.0);
    canvas.fill_rounded_rect(swap_r, 8.0, pal.control_bg);
    canvas.stroke_rounded_rect(swap_r, 8.0, pal.border, 1.0);
    draw_ui_icon(canvas, UiIcon::ArrowLeftRight, RectF::new(swap_r.x + 8.0, cy + 7.5, 13.0, 13.0), pal.text_secondary, 2.0);
    canvas.draw_text(RectF::new(swap_r.x + 25.0, cy, swap_w - 30.0, 28.0), swap_lbl, text_style(11.0, 600, pal.text_primary));
    hits.push(swap_r, HitAction::ContentAction("idle:swap"), true);

    cy += 38.0;

    // 2. Preview Stage (74px tall matching WebView2)
    let stage_h = 74.0;
    let stage = RectF::new(px, cy, pw, stage_h);
    let stage_bg = if pal.is_light { RgbaColor::new(0, 0, 0, 0.04) } else { RgbaColor::rgb(11, 12, 16) };
    canvas.fill_rounded_rect(stage, 14.0, stage_bg);
    canvas.stroke_rounded_rect(stage, 14.0, pal.border, 1.0);

    let pill_w = 276.0_f32.min(pw - 24.0);
    let pill = RectF::new(stage.center_x() - pill_w * 0.5, stage.center_y() - 16.0, pill_w, 32.0);
    canvas.fill_rounded_rect(pill, 16.0, RgbaColor::BLACK);
    canvas.stroke_rounded_rect(pill, 16.0, RgbaColor::new(255, 255, 255, 0.12), 1.0);

    let slot_w = (pill.w - 24.0) / 3.0;
    for (i, (side, item, align)) in [
        (IdleSlotSide::Left, idle.layout.left, TextAlign::Left),
        (IdleSlotSide::Center, idle.layout.center, TextAlign::Center),
        (IdleSlotSide::Right, idle.layout.right, TextAlign::Right),
    ].into_iter().enumerate() {
        let sr = RectF::new(pill.x + 12.0 + i as f32 * slot_w, pill.y + 4.0, slot_w, 24.0);
        if side == idle.active_slot {
            canvas.stroke_rounded_rect(sr, 12.0, RgbaColor::new(255, 255, 255, 0.25), 1.0);
        }
        let color = match item {
            IdleSlotItem::Battery => RgbaColor::rgb(74, 222, 128),
            IdleSlotItem::None => RgbaColor::new(255, 255, 255, 0.35),
            _ => RgbaColor::rgb(244, 244, 245),
        };
        let mut text_r = sr.inset(6.0, 0.0);
        if item == IdleSlotItem::Battery && i == 0 {
            draw_ui_icon(canvas, UiIcon::Battery, RectF::new(text_r.x, sr.center_y() - 5.5, 11.0, 11.0), color, 2.0);
            text_r.x += 14.0;
            text_r.w -= 14.0;
        }
        let mut st = text_style(10.5, 700, color);
        st.align = align;
        canvas.draw_text(text_r, &slot_preview_text(item, state, is_id), st);
    }

    cy += stage_h + 14.0;

    // 3. Single-row Horizontal Slot Selector (LEFT / CENTER / RIGHT)
    let gap = 10.0;
    let col_w = (pw - gap * 2.0) / 3.0;
    let selector_h = 38.0;
    for (idx, (side, short_lbl, item, act)) in [
        (IdleSlotSide::Left, if is_id { "KIRI" } else { "LEFT" }, idle.layout.left, "idle:slot:left"),
        (IdleSlotSide::Center, if is_id { "TENGAH" } else { "CENTER" }, idle.layout.center, "idle:slot:center"),
        (IdleSlotSide::Right, if is_id { "KANAN" } else { "RIGHT" }, idle.layout.right, "idle:slot:right"),
    ].into_iter().enumerate() {
        let sx = px + idx as f32 * (col_w + gap);
        let r = RectF::new(sx, cy, col_w, selector_h);
        let active = side == idle.active_slot;
        let bg = if active { RgbaColor::new(10, 132, 255, 0.14) } else { pal.control_bg };
        canvas.fill_rounded_rect(r, 10.0, bg);
        canvas.stroke_rounded_rect(r, 10.0, if active { blue } else { pal.border }, 1.0);

        canvas.draw_text(
            RectF::new(sx + 12.0, cy, 60.0, selector_h),
            short_lbl,
            text_style(10.0, 700, if active { RgbaColor::rgb(96, 165, 250) } else { pal.text_muted }),
        );
        let m = item_meta(item);
        let mut vst = text_style(12.0, 600, if active { RgbaColor::rgb(147, 197, 253) } else { pal.text_primary });
        vst.align = TextAlign::Right;
        canvas.draw_text(
            RectF::new(sx + 68.0, cy, col_w - 80.0, selector_h),
            if is_id { m.label_id } else { m.label_en },
            vst,
        );
        hits.push(r, HitAction::ContentAction(act), true);
    }

    cy += selector_h + 14.0;

    // 4. Compact 3x5 Grid of 15 Single-line Option Buttons
    let active_item = match idle.active_slot {
        IdleSlotSide::Left => idle.layout.left,
        IdleSlotSide::Center => idle.layout.center,
        IdleSlotSide::Right => idle.layout.right,
    };
    let slot_name = match (idle.active_slot, is_id) {
        (IdleSlotSide::Left, true) => "Kiri",
        (IdleSlotSide::Left, false) => "Left",
        (IdleSlotSide::Center, true) => "Tengah",
        (IdleSlotSide::Center, false) => "Center",
        (IdleSlotSide::Right, true) => "Kanan",
        (IdleSlotSide::Right, false) => "Right",
    };
    let prompt = if is_id { format!("Pilih item untuk slot {slot_name}:") } else { format!("Select item for {slot_name} slot:") };
    canvas.draw_text(RectF::new(px, cy, pw, 16.0), &prompt, text_style(11.5, 500, pal.text_secondary));
    cy += 22.0;

    let item_gap = 8.0;
    let card_w = (pw - item_gap * 2.0) / 3.0;
    let item_h = 40.0;
    for (idx, opt) in IDLE_OPTIONS.iter().enumerate() {
        let col = (idx % 3) as f32;
        let row = (idx / 3) as f32;
        let ix = px + col * (card_w + item_gap);
        let iy = cy + row * (item_h + item_gap);
        let ir = RectF::new(ix, iy, card_w, item_h);
        let selected = opt.item == active_item;

        let bg = if selected { blue } else { pal.control_bg };
        canvas.fill_rounded_rect(ir, 10.0, bg);
        canvas.stroke_rounded_rect(ir, 10.0, if selected { RgbaColor::rgb(56, 152, 255) } else { pal.border }, 1.0);

        let icon_color = if selected { RgbaColor::WHITE } else { opt.accent };
        let label_color = if selected { RgbaColor::WHITE } else { pal.text_primary };
        draw_ui_icon(canvas, opt.icon, RectF::new(ix + 12.0, iy + 12.0, 14.0, 14.0), icon_color, 2.0);
        canvas.draw_text_ellipsis(
            RectF::new(ix + 34.0, iy, card_w - 44.0, item_h),
            if is_id { opt.label_id } else { opt.label_en },
            text_style(12.0, if selected { 700 } else { 500 }, label_color),
        );
        hits.push(ir, HitAction::ContentAction(opt.action_id), true);
    }

    card_h + 12.0
}
