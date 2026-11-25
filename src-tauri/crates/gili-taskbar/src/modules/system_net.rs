use crate::icons::draw_wifi_icon;
use crate::model::{NavbarModuleView, TaskbarState};
use crate::modules::primitives::{
    draw_cpu_icon, draw_wifi_off_icon, measure_two_line_width, paint_corner_badge,
    paint_module_shell, paint_sparkline_bars, paint_two_line_text,
};
use crate::renderer::{TaskbarHitAction, TaskbarHitMap, TaskbarPalette};
use gili_core::color::RgbaColor;
use gili_core::i18n::Language;
use gili_native_gfx::{GfxCanvas, PointF, RectF, SizeF};

pub fn measure_system_monitor(
    canvas: &GfxCanvas<'_>,
    view: NavbarModuleView,
    slot_size: f32,
    is_vertical: bool,
    state: &TaskbarState,
) -> SizeF {
    if view == NavbarModuleView::Compact || is_vertical {
        return SizeF::new(slot_size, slot_size);
    }
    let sys = &state.modules_data.system_monitor;
    let cpu_lbl = sys.cpu_pct.map(|v| format!("CPU {v}%")).unwrap_or_else(|| "CPU --".into());
    let ram_lbl = sys.ram_pct.map(|v| format!("RAM {v}%")).unwrap_or_else(|| "RAM --".into());
    let tw = measure_two_line_width(canvas, &cpu_lbl, 11.5, 700, &ram_lbl, 10.0, 100.0);
    // px-3(24) + 6 bars (6*2.5 + 5*2 = 25) + gap-2.5(10) + tw + border(2)
    SizeF::new((24.0 + 25.0 + 10.0 + tw + 2.0).round(), slot_size)
}

pub fn paint_system_monitor(
    canvas: &mut GfxCanvas<'_>,
    view: NavbarModuleView,
    rect: RectF,
    is_vertical: bool,
    is_hovered: bool,
    state: &TaskbarState,
    pal: &TaskbarPalette,
    hits: &mut TaskbarHitMap,
) {
    let is_compact = view == NavbarModuleView::Compact || is_vertical;
    let sys = &state.modules_data.system_monitor;
    paint_module_shell(canvas, rect, is_compact, is_hovered, false, pal, None);

    if is_compact {
        let cpu_fg = if pal.is_light { pal.fg_primary } else { RgbaColor::rgb(228, 228, 231) };
        draw_cpu_icon(canvas, rect.center_x(), rect.center_y(), 15.0, cpu_fg);
        let badge = sys.cpu_pct.map(|v| format!("{v}%")).unwrap_or_else(|| "--".into());
        paint_corner_badge(
            canvas,
            rect,
            &badge,
            RgbaColor::rgb(16, 185, 129),
            RgbaColor::rgb(5, 46, 22),
            8.5,
        );
    } else {
        paint_sparkline_bars(
            canvas,
            rect.x + 13.0,
            rect.center_y(),
            &sys.cpu_history,
            RgbaColor::rgb(16, 185, 129),
            RgbaColor::rgb(52, 211, 153),
        );
        let cpu_lbl = sys.cpu_pct.map(|v| format!("CPU {v}%")).unwrap_or_else(|| "CPU --".into());
        let ram_lbl = sys.ram_pct.map(|v| format!("RAM {v}%")).unwrap_or_else(|| "RAM --".into());
        let tx = rect.x + 13.0 + 25.0 + 10.0;
        let tw = (rect.right() - 12.0 - tx).clamp(24.0, 100.0);
        paint_two_line_text(
            canvas,
            tx,
            rect.center_y(),
            tw,
            &cpu_lbl,
            11.5,
            700,
            pal.fg_primary,
            &ram_lbl,
            10.0,
            if pal.is_light { pal.fg_muted } else { RgbaColor::rgb(161, 161, 170) },
        );
    }
    hits.push(rect, TaskbarHitAction::ModuleClick("pantau_sistem".into()));
}

fn net_labels(state: &TaskbarState) -> (String, String) {
    let net = &state.modules_data.network;
    let is_id = state.language == Language::Id;
    let unit = if is_id { "Mb/s" } else { "Mbps" };
    let fmt_speed = |v: f32| {
        if (v - v.round()).abs() < 0.05 {
            format!("{} {unit}", v.round() as i32)
        } else {
            format!("{v:.1} {unit}")
        }
    };
    let fmt_num = |v: f32| {
        if (v - v.round()).abs() < 0.05 {
            format!("{}", v.round() as i32)
        } else {
            format!("{v:.1}")
        }
    };
    let ping = match net.ping_ms {
        Some(ms) => format!("{ms} ms"),
        None => if is_id { "Luring".into() } else { "Offline".into() },
    };
    (format!("↓ {}", fmt_speed(net.down_mbps)), format!("↑ {} · {ping}", fmt_num(net.up_mbps)))
}

pub fn measure_network(
    canvas: &GfxCanvas<'_>,
    view: NavbarModuleView,
    slot_size: f32,
    is_vertical: bool,
    state: &TaskbarState,
) -> SizeF {
    if view == NavbarModuleView::Compact || is_vertical {
        return SizeF::new(slot_size, slot_size);
    }
    let (top, bot) = net_labels(state);
    let tw = measure_two_line_width(canvas, &top, 11.5, 700, &bot, 10.0, 130.0);
    // px-3(24) + wifi(15) + gap-2.5(10) + tw + border(2)
    SizeF::new((24.0 + 15.0 + 10.0 + tw + 2.0).round(), slot_size)
}

pub fn paint_network(
    canvas: &mut GfxCanvas<'_>,
    view: NavbarModuleView,
    rect: RectF,
    is_vertical: bool,
    is_hovered: bool,
    state: &TaskbarState,
    pal: &TaskbarPalette,
    hits: &mut TaskbarHitMap,
) {
    let is_compact = view == NavbarModuleView::Compact || is_vertical;
    let net = &state.modules_data.network;
    paint_module_shell(canvas, rect, is_compact, is_hovered, false, pal, None);

    let online_green = if pal.is_light { RgbaColor::rgb(4, 120, 87) } else { RgbaColor::rgb(16, 185, 129) };
    let offline_gray = if pal.is_light { pal.fg_muted } else { RgbaColor::rgb(161, 161, 170) };

    if is_compact {
        if net.is_online {
            draw_wifi_icon(canvas, rect.center_x(), rect.center_y(), 15.0, online_green);
        } else {
            draw_wifi_off_icon(canvas, rect.center_x(), rect.center_y(), 15.0, offline_gray);
        }
        let dot_c = if net.is_online { RgbaColor::rgb(16, 185, 129) } else { RgbaColor::rgb(113, 113, 122) };
        canvas.fill_circle(PointF::new(rect.right() - 9.0, rect.bottom() - 9.0), 3.0, dot_c);
    } else {
        let icx = rect.x + 13.0 + 7.5;
        if net.is_online {
            draw_wifi_icon(canvas, icx, rect.center_y(), 15.0, online_green);
        } else {
            draw_wifi_off_icon(canvas, icx, rect.center_y(), 15.0, offline_gray);
        }
        let (top, bot) = net_labels(state);
        let tx = icx + 7.5 + 10.0;
        let tw = (rect.right() - 12.0 - tx).clamp(24.0, 130.0);
        paint_two_line_text(
            canvas,
            tx,
            rect.center_y(),
            tw,
            &top,
            11.5,
            700,
            pal.fg_primary,
            &bot,
            10.0,
            if pal.is_light { pal.fg_muted } else { RgbaColor::rgb(161, 161, 170) },
        );
    }
    hits.push(rect, TaskbarHitAction::ModuleClick("jaringan".into()));
}
