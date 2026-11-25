use crate::icons::{draw_cloud_sun_icon, draw_map_pin_icon};
use crate::model::{StandbyPrayerState, StandbyWeatherState};
use gili_core::color::RgbaColor;
use gili_core::i18n::{describe_weather_code, Language};
use gili_core::theme::StandbyPalette;
use gili_native_gfx::{FontFamilyKind, GfxCanvas, PointF, RectF, TextAlign, TextStyle, VAlign};

/// 1:1 Direct2D port of src/components/standby/widgets/StandbyWeatherPrayerWidget.tsx
pub fn paint_weather_prayer_widget(
    canvas: &mut GfxCanvas<'_>,
    bounds: RectF,
    viewport_w: f32,
    viewport_h: f32,
    palette: &StandbyPalette,
    language: Language,
    weather: Option<&StandbyWeatherState>,
    prayer: &StandbyPrayerState,
) {
    let pad_x = if viewport_w >= 640.0 { 20.0 } else { 12.0 };
    let inner = bounds.inset(pad_x, 8.0);
    let icon_color = if palette.night {
        palette.text_primary
    } else {
        RgbaColor::rgb(0xff, 0x9f, 0x0a)
    };

    // --- Top Section: Location + Big Temp + Weather Icon ---
    let loc_size = (viewport_w * 0.012).min(viewport_h * 0.021).clamp(13.0, 17.0);
    let loc_name = weather
        .map(|w| w.location_name.as_str())
        .unwrap_or(&prayer.location_name);
    let loc_h = loc_size * 1.5;

    draw_map_pin_icon(canvas, inner.x, inner.y + (loc_h - 15.0) * 0.5, 15.0, palette.text_secondary);
    let loc_style = TextStyle {
        family: FontFamilyKind::Sans,
        size: loc_size,
        weight: 600,
        color: palette.text_secondary,
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.0,
        no_wrap: true,
    };
    canvas.draw_text_ellipsis(
        RectF::new(inner.x + 21.0, inner.y, (inner.w - 84.0).max(40.0), loc_h),
        loc_name,
        loc_style,
    );

    if let Some(w) = weather {
        let temp_size = (viewport_w * 0.066).min(viewport_h * 0.115).clamp(54.0, 98.0);
        let desc_size = (viewport_w * 0.016).min(viewport_h * 0.028).clamp(15.0, 22.0);
        let temp_style = TextStyle {
            family: FontFamilyKind::Sans,
            size: temp_size,
            weight: 700,
            color: palette.text_primary,
            align: TextAlign::Left,
            valign: VAlign::Top,
            tabular_nums: true,
            tracking_em: -0.04,
            no_wrap: true,
        };
        let desc_style = TextStyle {
            family: FontFamilyKind::Sans,
            size: desc_size,
            weight: 500,
            color: palette.text_secondary,
            align: TextAlign::Left,
            valign: VAlign::Top,
            tabular_nums: false,
            tracking_em: 0.0,
            no_wrap: true,
        };
        let mt = canvas.measure_text(&w.temp, temp_style, inner.w);
        let desc = describe_weather_code(w.code, language);
        let md = canvas.measure_text(desc, desc_style, inner.w);

        // CSS leading-none trims (mt.height - temp_size)/2 from top of DirectWrite em-box
        let half_lead = (mt.height - temp_size) * 0.5;
        let temp_y = inner.y + loc_h + 8.0 - half_lead;
        let baseline_y = temp_y + mt.baseline;
        canvas.draw_text(
            RectF::new(inner.x, temp_y, mt.width + 8.0, mt.height + 4.0),
            &w.temp,
            temp_style,
        );
        let desc_x = inner.x + mt.width + 14.0;
        let avail_desc = inner.right() - 64.0 - desc_x;
        if avail_desc > 40.0 {
            canvas.draw_text_ellipsis(
                RectF::new(desc_x, baseline_y - md.baseline, avail_desc, md.height + 4.0),
                desc,
                desc_style,
            );
        }
    }

    draw_cloud_sun_icon(canvas, inner.right() - 46.0, inner.y + 8.0, 46.0, icon_color);

    // --- Bottom Section: Next Prayer Row with 1px top divider ---
    let name_size = (viewport_w * 0.022).min(viewport_h * 0.04).clamp(20.0, 32.0);
    let time_size = (viewport_w * 0.025).min(viewport_h * 0.044).clamp(22.0, 36.0);
    let sub_size = (viewport_w * 0.0105).min(viewport_h * 0.019).clamp(12.0, 14.5);

    let left_h = 11.5 * 1.5 + 2.0 + name_size * 1.25;
    let right_h = time_size + 4.0 + sub_size * 1.5;
    let bottom_content_h = left_h.max(right_h);
    let divider_y = inner.bottom() - bottom_content_h - 21.0;
    canvas.draw_line(
        PointF::new(inner.x, divider_y + 0.5),
        PointF::new(inner.right(), divider_y + 0.5),
        palette.card_border,
        1.0,
        false,
    );

    let row_y = divider_y + 21.0;
    let next_entry = prayer
        .entries
        .get(prayer.next_index)
        .or_else(|| prayer.entries.first());

    let label_color = if palette.night {
        palette.text_primary
    } else {
        RgbaColor::rgb(0x30, 0xd1, 0x58)
    };
    let label_txt = if language.is_id() {
        "SHOLAT BERIKUTNYA"
    } else {
        "NEXT PRAYER"
    };
    let left_top = row_y + (bottom_content_h - left_h) * 0.5;
    canvas.draw_text(
        RectF::new(inner.x, left_top, inner.w * 0.6, 17.5),
        label_txt,
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 11.5,
            weight: 700,
            color: label_color,
            align: TextAlign::Left,
            valign: VAlign::Center,
            tabular_nums: false,
            tracking_em: 0.08,
            no_wrap: true,
        },
    );

    if let Some(entry) = next_entry {
        let p_name = if language.is_id() { entry.name_id } else { entry.name_en };
        canvas.draw_text_ellipsis(
            RectF::new(inner.x, left_top + 11.5 * 1.5 + 2.0, inner.w * 0.58, name_size * 1.25),
            p_name,
            TextStyle {
                family: FontFamilyKind::Sans,
                size: name_size,
                weight: 700,
                color: palette.text_primary,
                align: TextAlign::Left,
                valign: VAlign::Center,
                tabular_nums: false,
                tracking_em: 0.0,
                no_wrap: true,
            },
        );

        let right_top = row_y + (bottom_content_h - right_h) * 0.5;
        let time_style = TextStyle {
            family: FontFamilyKind::Sans,
            size: time_size,
            weight: 700,
            color: palette.text_primary,
            align: TextAlign::Right,
            valign: VAlign::Top,
            tabular_nums: true,
            tracking_em: 0.0,
            no_wrap: true,
        };
        let tm = canvas.measure_text(&entry.time, time_style, inner.w * 0.55);
        let t_half_lead = (tm.height - time_size) * 0.5;
        canvas.draw_text(
            RectF::new(inner.x + inner.w * 0.45, right_top - t_half_lead, inner.w * 0.55, tm.height + 2.0),
            &entry.time,
            time_style,
        );

        let cd_label = if language.is_id() {
            format!("dalam {}", prayer.countdown_text)
        } else {
            format!("in {}", prayer.countdown_text)
        };
        canvas.draw_text(
            RectF::new(
                inner.x + inner.w * 0.45,
                right_top + time_size + 4.0,
                inner.w * 0.55,
                sub_size * 1.5,
            ),
            &cd_label,
            TextStyle {
                family: FontFamilyKind::Sans,
                size: sub_size,
                weight: 500,
                color: palette.text_secondary,
                align: TextAlign::Right,
                valign: VAlign::Center,
                tabular_nums: true,
                tracking_em: 0.0,
                no_wrap: true,
            },
        );
    }
}
