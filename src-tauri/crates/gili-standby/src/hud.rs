use crate::icons::{
    draw_clock_icon, draw_cloud_sun_icon, draw_layout_grid_icon, draw_moon_icon, draw_music_icon,
    draw_settings_icon, draw_sun_icon, draw_x_icon,
};
use crate::model::StandbyState;
use crate::overlay::{StandbyHitAction, StandbyHitMap};
use gili_core::color::RgbaColor;
use gili_core::config::standby::StandbyScreen;
use gili_core::theme::StandbyPalette;
use gili_native_gfx::{FontFamilyKind, GfxCanvas, PointF, RectF, TextAlign, TextStyle, VAlign};

const SCREENS: [StandbyScreen; 4] = [
    StandbyScreen::Widgets,
    StandbyScreen::Clock,
    StandbyScreen::Media,
    StandbyScreen::Weather,
];

fn status_text(state: &StandbyState) -> &'static str {
    let is_id = state.language.is_id();
    if state.close_on_activity {
        if state.deep_eco_active {
            if is_id { "Screensaver Hemat Daya · Gerakkan mouse untuk keluar" } else { "Screensaver Eco · Move mouse to exit" }
        } else if is_id {
            "StandBy Idle · Gerakkan mouse untuk keluar"
        } else {
            "StandBy Idle · Move mouse to exit"
        }
    } else if state.trigger == "secondary_permanent" {
        if state.deep_eco_active {
            if is_id { "Monitor Ke-2 · Mode Screensaver Hemat Daya" } else { "2nd Display · Screensaver Eco Mode" }
        } else if is_id {
            "Monitor Ke-2 · Always-On"
        } else {
            "2nd Display · Always-On"
        }
    } else if state.deep_eco_active {
        if is_id { "StandBy · Mode Screensaver Hemat Daya · Tekan Esc" } else { "StandBy · Screensaver Eco Mode · Press Esc" }
    } else if is_id {
        "StandBy · Tekan Esc untuk keluar"
    } else {
        "StandBy · Press Esc to exit"
    }
}

fn paint_hud_pill(canvas: &mut GfxCanvas<'_>, rect: RectF, palette: &StandbyPalette) {
    let r = rect.h * 0.5;
    canvas.fill_rounded_rect(rect, r, palette.hud_bg);
    canvas.stroke_rounded_rect(rect.inset(0.5, 0.5), (r - 0.5).max(1.0), palette.card_border, 1.0);
}

/// 1:1 Direct2D port of StandbyApp.tsx floating top & bottom HUD chrome.
pub fn paint_standby_hud(
    canvas: &mut GfxCanvas<'_>,
    width: f32,
    height: f32,
    state: &StandbyState,
    palette: &StandbyPalette,
    hits: &mut StandbyHitMap,
) {
    let top_opacity = if state.close_on_activity {
        0.90
    } else {
        state.hud_opacity.clamp(0.0, 1.0)
    };
    if top_opacity <= 0.01 {
        return;
    }

    let use_top_layer = top_opacity < 0.995;
    if use_top_layer {
        canvas.push_layer_opacity(RectF::new(0.0, 0.0, width, 96.0), top_opacity);
    }

    // Header: px-6 pt-5 flex items-center justify-between
    let header_x = 24.0;
    let header_w = (width - 48.0).max(200.0);
    let header_top = 20.0;
    let header_h = if state.close_on_activity { 32.0 } else { 40.0 };
    let header_cy = header_top + header_h * 0.5;

    // 1. Left Status Pill: px-3.5 py-1.5 rounded-full border text-[12px] font-semibold gap-2
    let status_lbl = status_text(state);
    let status_style = TextStyle {
        family: FontFamilyKind::Sans,
        size: 12.0,
        weight: 600,
        color: palette.text_secondary,
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.0,
        no_wrap: true,
    };
    let sm = canvas.measure_text(status_lbl, status_style, 460.0);
    let left_h = 32.0; // 18px line + 12px py + 2px border
    let left_w = 15.0 + 8.0 + 8.0 + sm.width + 15.0; // border(1)+px(14)+dot(8)+gap(8)+text+px(14)+border(1)
    let left_rect = RectF::new(header_x, header_cy - left_h * 0.5, left_w, left_h);
    paint_hud_pill(canvas, left_rect, palette);

    let dot_col = if palette.night {
        palette.text_primary
    } else {
        RgbaColor::rgb(0x30, 0xd1, 0x58)
    };
    canvas.fill_circle(PointF::new(left_rect.x + 15.0 + 4.0, left_rect.center_y()), 4.0, dot_col);
    canvas.draw_text(
        RectF::new(left_rect.x + 15.0 + 16.0, left_rect.y, sm.width + 4.0, left_h),
        status_lbl,
        status_style,
    );

    if !state.close_on_activity {
        // 2. Right Controls: [Moon/Sun 36x36] [gap 8] [Settings 36x36] [gap 8] [Exit px-3.5 h-9]
        let exit_lbl = if state.language.is_id() { "Keluar" } else { "Exit" };
        let exit_style = TextStyle {
            family: FontFamilyKind::Sans,
            size: 12.0,
            weight: 600,
            color: palette.text_primary,
            align: TextAlign::Left,
            valign: VAlign::Center,
            tabular_nums: false,
            tracking_em: 0.0,
            no_wrap: true,
        };
        let em = canvas.measure_text(exit_lbl, exit_style, 100.0);
        let exit_w = 15.0 + 15.0 + 6.0 + em.width + 15.0;
        let btn_h = 36.0;
        let right_w = 36.0 + 8.0 + 36.0 + 8.0 + exit_w;
        let right_x = header_x + header_w - right_w;
        let btn_y = header_cy - btn_h * 0.5;

        let night_rect = RectF::new(right_x, btn_y, 36.0, 36.0);
        paint_hud_pill(canvas, night_rect, palette);
        if palette.night {
            draw_sun_icon(canvas, night_rect.center_x() - 8.0, night_rect.center_y() - 8.0, 16.0, palette.text_primary);
        } else {
            draw_moon_icon(canvas, night_rect.center_x() - 8.0, night_rect.center_y() - 8.0, 16.0, palette.text_primary);
        }
        hits.push(night_rect, StandbyHitAction::ToggleNightMode);

        let settings_rect = RectF::new(right_x + 44.0, btn_y, 36.0, 36.0);
        paint_hud_pill(canvas, settings_rect, palette);
        draw_settings_icon(canvas, settings_rect.center_x() - 8.0, settings_rect.center_y() - 8.0, 16.0, palette.text_primary);
        hits.push(settings_rect, StandbyHitAction::OpenSettings);

        let exit_rect = RectF::new(right_x + 88.0, btn_y, exit_w, btn_h);
        paint_hud_pill(canvas, exit_rect, palette);
        draw_x_icon(canvas, exit_rect.x + 15.0, exit_rect.center_y() - 7.5, 15.0, palette.text_primary);
        canvas.draw_text(
            RectF::new(exit_rect.x + 15.0 + 15.0 + 6.0, exit_rect.y, em.width + 4.0, btn_h),
            exit_lbl,
            exit_style,
        );
        hits.push(exit_rect, StandbyHitAction::Dismiss);

        // 3. Center Screen Switcher Nav (exact CSS flexbox justify-between centering)
        let is_id = state.language.is_id();
        let tab_labels: [(StandbyScreen, &str); 4] = [
            (StandbyScreen::Widgets, if is_id { "Widget" } else { "Widgets" }),
            (StandbyScreen::Clock, if is_id { "Jam" } else { "Clock" }),
            (StandbyScreen::Media, "Media"),
            (StandbyScreen::Weather, if is_id { "Cuaca" } else { "Weather" }),
        ];
        let tab_style = TextStyle {
            family: FontFamilyKind::Sans,
            size: 12.0,
            weight: 600,
            color: palette.text_secondary,
            align: TextAlign::Left,
            valign: VAlign::Center,
            tabular_nums: false,
            tracking_em: 0.0,
            no_wrap: true,
        };
        let mut tab_widths = [0.0_f32; 4];
        let mut total_tabs_w = 0.0_f32;
        for (i, &(_, lbl)) in tab_labels.iter().enumerate() {
            let m = canvas.measure_text(lbl, tab_style, 120.0);
            let tw = 14.0 + 14.0 + 6.0 + m.width + 14.0; // px-3.5 + icon(14) + gap-1.5(6) + text + px-3.5
            tab_widths[i] = tw;
            total_tabs_w += tw;
        }
        let nav_w = 10.0 + total_tabs_w + 12.0; // border(2) + p-1(8) + 3 * gap-1(12)
        let nav_h = 40.0; // border(2) + p-1(8) + tab_h(30)
        let free_space = (header_w - left_w - nav_w - right_w).max(0.0);
        let nav_x = header_x + left_w + free_space * 0.5;
        let nav_rect = RectF::new(nav_x, header_cy - nav_h * 0.5, nav_w, nav_h);
        paint_hud_pill(canvas, nav_rect, palette);

        let mut tx = nav_rect.x + 5.0; // 1px border + 4px p-1
        let ty = nav_rect.y + 5.0;
        let tab_h = 30.0;
        for (i, &(scr, lbl)) in tab_labels.iter().enumerate() {
            let active = state.config.active_screen == scr;
            let tr = RectF::new(tx, ty, tab_widths[i], tab_h);
            if active {
                let bg = if palette.night { palette.text_primary } else { RgbaColor::WHITE };
                canvas.fill_rounded_rect(tr, tab_h * 0.5, bg);
            }
            let fg = if active { RgbaColor::BLACK } else { palette.text_secondary };
            let ix = tr.x + 14.0;
            let iy = tr.center_y() - 7.0;
            match scr {
                StandbyScreen::Widgets => draw_layout_grid_icon(canvas, ix, iy, 14.0, fg),
                StandbyScreen::Clock => draw_clock_icon(canvas, ix, iy, 14.0, fg),
                StandbyScreen::Media => draw_music_icon(canvas, ix, iy, 14.0, fg),
                StandbyScreen::Weather => draw_cloud_sun_icon(canvas, ix, iy, 14.0, fg),
            }
            canvas.draw_text(
                RectF::new(ix + 14.0 + 6.0, tr.y, tr.w - 30.0, tab_h),
                lbl,
                TextStyle { color: fg, ..tab_style },
            );
            hits.push(tr, StandbyHitAction::SelectScreen(scr));
            tx += tab_widths[i] + 4.0;
        }
    }

    if use_top_layer {
        canvas.pop_layer();
    }

    // 4. Bottom Page Indicator Pill (auto-hides with HUD and hidden in close_on_activity mode)
    if !state.close_on_activity && state.hud_opacity > 0.01 {
        let use_bot_layer = state.hud_opacity < 0.995;
        if use_bot_layer {
            canvas.push_layer_opacity(RectF::new(0.0, height - 64.0, width, 64.0), state.hud_opacity);
        }
        let dot_gap = 8.0;
        let dots_w: f32 = SCREENS
            .iter()
            .map(|&s| if s == state.config.active_screen { 22.0 } else { 6.0 })
            .sum::<f32>()
            + 3.0 * dot_gap;
        let pill_w = 26.0 + dots_w; // border(2) + px-3(24)
        let pill_h = 20.0; // border(2) + py-1.5(12) + h-1.5(6)
        let pill_rect = RectF::new((width - pill_w) * 0.5, height - 20.0 - pill_h, pill_w, pill_h);
        paint_hud_pill(canvas, pill_rect, palette);

        let mut dx = pill_rect.x + 13.0;
        let dy = pill_rect.center_y() - 3.0;
        for &scr in &SCREENS {
            let active = scr == state.config.active_screen;
            let dw = if active { 22.0 } else { 6.0 };
            let col = if active {
                palette.text_primary.with_alpha(0.95)
            } else {
                palette.text_secondary.with_alpha(0.36)
            };
            canvas.fill_rounded_rect(RectF::new(dx, dy, dw, 6.0), 3.0, col);
            hits.push(
                RectF::new(dx - 3.0, pill_rect.y, dw + 6.0, pill_h),
                StandbyHitAction::SelectScreen(scr),
            );
            dx += dw + dot_gap;
        }
        if use_bot_layer {
            canvas.pop_layer();
        }
    }
}
