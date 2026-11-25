use crate::icons::{
    draw_battery_icon, draw_external_link_icon, draw_refresh_icon, draw_trash_icon,
};
use crate::model::{FlyoutAction, FlyoutHitMap, FlyoutUiRuntime};
use crate::popovers::helpers::{paint_button, paint_empty_text, paint_progress_bar};
use crate::popovers::{ModulePopoverData, ModulePopoverState};
use crate::theme::{paint_flyout_card, paint_flyout_chip, FlyoutPalette};
use gili_core::color::RgbaColor;
use gili_core::i18n::Language;
use gili_native_gfx::{FontFamilyKind, GfxCanvas, RectF, TextAlign, TextStyle, VAlign};

pub fn paint(
    canvas: &mut GfxCanvas<'_>,
    body: RectF,
    state: &ModulePopoverState,
    pal: &FlyoutPalette,
    ui: &FlyoutUiRuntime,
    hits: &mut FlyoutHitMap,
) -> f32 {
    let is_id = state.language == Language::Id;
    let id = state.module_id;
    let mut y = body.y - ui.scroll_y;

    match &state.data {
        ModulePopoverData::SystemMonitor {
            cpu_pct,
            cpu_ghz,
            ram_pct,
            ram_used_gb,
            ram_total_gb,
            top_process,
            clean_status,
        } => {
            canvas.draw_text(
                RectF::new(body.x, y, body.w * 0.65, 18.0),
                &format!("CPU ({cpu_ghz:.2} GHz)"),
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 11.0,
                    weight: 600,
                    color: pal.text,
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            canvas.draw_text(
                RectF::new(body.x + body.w * 0.65, y, body.w * 0.35, 18.0),
                &format!("{:.0}%", cpu_pct),
                TextStyle {
                    family: FontFamilyKind::Mono,
                    size: 11.0,
                    weight: 700,
                    color: pal.status_green,
                    align: TextAlign::Right,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            paint_progress_bar(canvas, RectF::new(body.x, y + 21.0, body.w, 6.0), cpu_pct / 100.0, pal.status_green, pal);
            y += 38.0;

            canvas.draw_text(
                RectF::new(body.x, y, body.w * 0.70, 18.0),
                &format!("RAM ({ram_used_gb:.1}/{ram_total_gb:.0} GB)"),
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 11.0,
                    weight: 600,
                    color: pal.text,
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            canvas.draw_text(
                RectF::new(body.x + body.w * 0.70, y, body.w * 0.30, 18.0),
                &format!("{:.0}%", ram_pct),
                TextStyle {
                    family: FontFamilyKind::Mono,
                    size: 11.0,
                    weight: 700,
                    color: pal.link,
                    align: TextAlign::Right,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            paint_progress_bar(canvas, RectF::new(body.x, y + 21.0, body.w, 6.0), ram_pct / 100.0, RgbaColor::rgb(56, 189, 248), pal);
            y += 36.0;

            if let Some(proc_name) = top_process {
                canvas.draw_text(
                    RectF::new(body.x, y, 90.0, 18.0),
                    if is_id { "Proses terberat" } else { "Top process" },
                    TextStyle {
                        family: FontFamilyKind::Sans,
                        size: 10.5,
                        weight: 400,
                        color: pal.text_muted,
                        align: TextAlign::Left,
                        valign: VAlign::Center,
                        no_wrap: true,
                        ..Default::default()
                    },
                );
                canvas.draw_text_ellipsis(
                    RectF::new(body.x + 92.0, y, body.w - 92.0, 18.0),
                    proc_name,
                    TextStyle {
                        family: FontFamilyKind::Mono,
                        size: 10.5,
                        weight: 600,
                        color: pal.text_2,
                        align: TextAlign::Right,
                        valign: VAlign::Center,
                        no_wrap: true,
                        ..Default::default()
                    },
                );
                y += 24.0;
            }

            let clean_r = RectF::new(body.x, y + 4.0, body.w - 86.0, 28.0);
            paint_flyout_chip(canvas, clean_r, 7.0, pal, ui.is_hovered("sys:clean"));
            draw_trash_icon(canvas, clean_r.x + 13.0, clean_r.center_y(), 11.0, pal.text_2);
            let clean_lbl = clean_status.as_deref().unwrap_or(if is_id { "Bersihkan Temp" } else { "Clean Temp" });
            canvas.draw_text_ellipsis(
                RectF::new(clean_r.x + 24.0, clean_r.y, clean_r.w - 28.0, clean_r.h),
                clean_lbl,
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 10.5,
                    weight: 600,
                    color: pal.text,
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            hits.push_hover(clean_r, FlyoutAction::PopoverAction { module_id: id, action: "clean_temp".into() }, "sys:clean");

            let tm_r = RectF::new(clean_r.right() + 6.0, y + 4.0, 80.0, 28.0);
            paint_button(
                canvas,
                tm_r,
                "Task Mgr",
                RgbaColor::new(16, 185, 129, 0.20),
                pal.status_green,
                None,
                7.0,
                10.5,
            );
            hits.push_hover(tm_r, FlyoutAction::TriggerTaskManager, "sys:tm");
            y + 38.0
        }
        ModulePopoverData::Network {
            label,
            down_mbps,
            up_mbps,
            ping_ms,
            testing,
        } => {
            if !label.trim().is_empty() {
                canvas.draw_text_ellipsis(
                    RectF::new(body.x, y, body.w, 16.0),
                    label,
                    TextStyle {
                        family: FontFamilyKind::Sans,
                        size: 10.0,
                        weight: 600,
                        color: pal.text_muted,
                        align: TextAlign::Left,
                        valign: VAlign::Center,
                        no_wrap: true,
                        ..Default::default()
                    },
                );
                y += 18.0;
            }
            let cw = (body.w - 12.0) / 3.0;
            let ping_txt = if *testing {
                "...".into()
            } else {
                ping_ms
                    .map(|ms| format!("{ms} ms"))
                    .unwrap_or_else(|| "—".into())
            };
            let unit = if is_id { "Mb/s" } else { "Mbps" };
            let cols = [
                (if is_id { "Unduh" } else { "Download" }, format!("{down_mbps:.1} {unit}"), pal.status_green),
                (if is_id { "Unggah" } else { "Upload" }, format!("{up_mbps:.1} {unit}"), pal.link),
                ("Ping", ping_txt, pal.warning_text),
            ];
            for (i, (lbl, val, col)) in cols.into_iter().enumerate() {
                let cr = RectF::new(body.x + i as f32 * (cw + 6.0), y, cw, 50.0);
                paint_flyout_card(canvas, cr, pal, Some(8.0));
                canvas.draw_text(
                    RectF::new(cr.x + 4.0, cr.y + 6.0, cr.w - 8.0, 14.0),
                    lbl,
                    TextStyle {
                        family: FontFamilyKind::Sans,
                        size: 9.5,
                        weight: 500,
                        color: pal.text_muted,
                        align: TextAlign::Center,
                        valign: VAlign::Center,
                        no_wrap: true,
                        ..Default::default()
                    },
                );
                canvas.draw_text_ellipsis(
                    RectF::new(cr.x + 4.0, cr.y + 22.0, cr.w - 8.0, 20.0),
                    &val,
                    TextStyle {
                        family: FontFamilyKind::Mono,
                        size: 11.0,
                        weight: 700,
                        color: col,
                        align: TextAlign::Center,
                        valign: VAlign::Center,
                        no_wrap: true,
                        ..Default::default()
                    },
                );
            }
            y += 60.0;

            let ping_r = RectF::new(body.x, y, body.w - 78.0, 28.0);
            paint_flyout_chip(canvas, ping_r, 7.0, pal, ui.is_hovered("net:ping"));
            draw_refresh_icon(canvas, ping_r.x + 14.0, ping_r.center_y(), 11.0, pal.text_2);
            canvas.draw_text(
                RectF::new(ping_r.x + 24.0, ping_r.y, ping_r.w - 28.0, ping_r.h),
                if *testing {
                    if is_id { "Menguji..." } else { "Testing..." }
                } else if is_id {
                    "Uji Ping"
                } else {
                    "Test Ping"
                },
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 11.0,
                    weight: 600,
                    color: pal.text,
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            hits.push_hover(ping_r, FlyoutAction::PopoverAction { module_id: id, action: "test_ping".into() }, "net:ping");

            let wifi_r = RectF::new(ping_r.right() + 6.0, y, 72.0, 28.0);
            paint_button(canvas, wifi_r, "Wi-Fi", RgbaColor::new(16, 185, 129, 0.20), pal.status_green, None, 7.0, 11.0);
            hits.push_hover(wifi_r, FlyoutAction::SystemTarget("ms-settings:network-wifi".into()), "net:wifi");
            y + 34.0
        }
        ModulePopoverData::BatteryPower {
            has_battery,
            percent,
            charging,
            saver,
            seconds_remaining,
        } => {
            let hero = RectF::new(body.x, y, body.w, 54.0);
            paint_flyout_card(canvas, hero, pal, Some(9.0));
            let big = if *has_battery {
                format!("{percent}%")
            } else if is_id {
                "Sumber AC".into()
            } else {
                "AC Power".into()
            };
            let sub = if !has_battery {
                if is_id { "Sumber AC (Desktop)".into() } else { "AC Power (Desktop)".into() }
            } else if *charging {
                if is_id { "Mengisi daya".into() } else { "Charging".into() }
            } else if *saver {
                if is_id { "Penghemat baterai aktif".into() } else { "Battery saver active".into() }
            } else if let Some(sec) = seconds_remaining {
                let h = sec / 3600;
                let m = (sec % 3600) / 60;
                if is_id { format!("Sisa {h}j {m}m") } else { format!("{h}h {m}m remaining") }
            } else if is_id {
                "Menghitung sisa...".into()
            } else {
                "Estimating...".into()
            };
            canvas.draw_text(
                RectF::new(hero.x + 12.0, hero.y + 6.0, hero.w - 58.0, 24.0),
                &big,
                TextStyle {
                    family: FontFamilyKind::Mono,
                    size: 18.0,
                    weight: 700,
                    color: pal.text,
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            canvas.draw_text_ellipsis(
                RectF::new(hero.x + 12.0, hero.y + 32.0, hero.w - 58.0, 15.0),
                &sub,
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 10.5,
                    weight: 500,
                    color: pal.status_green,
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            draw_battery_icon(canvas, hero.right() - 24.0, hero.center_y(), *percent, *charging, pal.status_green);
            y += 64.0;

            let btn = RectF::new(body.x, y, body.w, 28.0);
            paint_flyout_chip(canvas, btn, 7.0, pal, ui.is_hovered("bat:pwr"));
            draw_external_link_icon(canvas, btn.x + 14.0, btn.center_y(), 10.0, pal.link);
            canvas.draw_text(
                RectF::new(btn.x + 26.0, btn.y, btn.w - 30.0, btn.h),
                if is_id { "Pengaturan Daya Windows" } else { "Windows Power Settings" },
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 11.0,
                    weight: 500,
                    color: pal.text,
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            hits.push_hover(btn, FlyoutAction::SystemTarget("ms-settings:powersleep".into()), "bat:pwr");
            y + 34.0
        }
        ModulePopoverData::GpuTemp {
            name,
            usage_pct,
            temp_c,
            fan_pct,
            vram_used_gb,
            vram_total_gb,
        } => {
            if !name.trim().is_empty() {
                canvas.draw_text_ellipsis(
                    RectF::new(body.x + 2.0, y, body.w - 4.0, 16.0),
                    name,
                    TextStyle {
                        family: FontFamilyKind::Sans,
                        size: 10.0,
                        weight: 600,
                        color: pal.text_muted,
                        align: TextAlign::Left,
                        valign: VAlign::Center,
                        no_wrap: true,
                        ..Default::default()
                    },
                );
                y += 18.0;
            }
            let cw = (body.w - 12.0) / 3.0;
            let cols = [
                (
                    if is_id { "Beban" } else { "Load" },
                    usage_pct.map(|v| format!("{v}%")).unwrap_or_else(|| "N/A".into()),
                    pal.text,
                ),
                (
                    if is_id { "Suhu" } else { "Temp" },
                    temp_c.map(|v| format!("{v}°C")).unwrap_or_else(|| "N/A".into()),
                    pal.warning_text,
                ),
                (
                    if is_id { "Kipas" } else { "Fan" },
                    fan_pct.map(|v| format!("{v}%")).unwrap_or_else(|| "Auto".into()),
                    pal.warning_text,
                ),
            ];
            for (i, (lbl, val, col)) in cols.into_iter().enumerate() {
                let cr = RectF::new(body.x + i as f32 * (cw + 6.0), y, cw, 50.0);
                paint_flyout_card(canvas, cr, pal, Some(8.0));
                canvas.draw_text(
                    RectF::new(cr.x + 4.0, cr.y + 6.0, cr.w - 8.0, 14.0),
                    lbl,
                    TextStyle {
                        family: FontFamilyKind::Sans,
                        size: 9.5,
                        weight: 500,
                        color: pal.text_muted,
                        align: TextAlign::Center,
                        valign: VAlign::Center,
                        no_wrap: true,
                        ..Default::default()
                    },
                );
                canvas.draw_text(
                    RectF::new(cr.x + 4.0, cr.y + 22.0, cr.w - 8.0, 20.0),
                    &val,
                    TextStyle {
                        family: FontFamilyKind::Mono,
                        size: 12.0,
                        weight: 700,
                        color: col,
                        align: TextAlign::Center,
                        valign: VAlign::Center,
                        no_wrap: true,
                        ..Default::default()
                    },
                );
            }
            y += 58.0;

            let vram_str = match (vram_used_gb, vram_total_gb) {
                (Some(u), Some(t)) => format!("{u:.1}/{t:.1} GB"),
                (None, Some(t)) => format!("{t:.1} GB"),
                _ => "N/A".into(),
            };
            canvas.draw_text(
                RectF::new(body.x + 4.0, y, 70.0, 20.0),
                "VRAM",
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 10.5,
                    weight: 500,
                    color: pal.text_muted,
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            canvas.draw_text(
                RectF::new(body.x + 74.0, y, body.w - 78.0, 20.0),
                &vram_str,
                TextStyle {
                    family: FontFamilyKind::Mono,
                    size: 10.5,
                    weight: 600,
                    color: pal.text,
                    align: TextAlign::Right,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            y += 28.0;

            let btn = RectF::new(body.x, y, body.w, 28.0);
            paint_button(
                canvas,
                btn,
                if is_id { "Buka Grafik Task Manager" } else { "Open Task Manager Graph" },
                RgbaColor::new(249, 115, 22, 0.22),
                pal.warning_text,
                None,
                7.0,
                11.0,
            );
            hits.push_hover(btn, FlyoutAction::TriggerTaskManager, "gpu:tm");
            y + 34.0
        }
        ModulePopoverData::Storage { drives } => {
            if drives.is_empty() {
                paint_empty_text(
                    canvas,
                    RectF::new(body.x, y, body.w, 42.0),
                    if is_id { "Memuat informasi disk..." } else { "Loading disk info..." },
                    pal,
                );
                y += 48.0;
            } else {
                for d in drives {
                    canvas.draw_text(
                        RectF::new(body.x, y, body.w * 0.48, 18.0),
                        &format!("Drive {} ({}%)", d.letter, d.used_pct),
                        TextStyle {
                            family: FontFamilyKind::Sans,
                            size: 11.0,
                            weight: 600,
                            color: pal.text,
                            align: TextAlign::Left,
                            valign: VAlign::Center,
                            no_wrap: true,
                            ..Default::default()
                        },
                    );
                    let free_lbl = if is_id {
                        format!("{:.0} GB bebas / {:.0}", d.free_gb, d.total_gb)
                    } else {
                        format!("{:.0} GB free / {:.0}", d.free_gb, d.total_gb)
                    };
                    canvas.draw_text_ellipsis(
                        RectF::new(body.x + body.w * 0.48, y, body.w * 0.52, 18.0),
                        &free_lbl,
                        TextStyle {
                            family: FontFamilyKind::Mono,
                            size: 10.0,
                            weight: 600,
                            color: pal.status_green,
                            align: TextAlign::Right,
                            valign: VAlign::Center,
                            no_wrap: true,
                            ..Default::default()
                        },
                    );
                    let col = if d.used_pct >= 90 { pal.status_red } else { pal.status_green };
                    paint_progress_bar(canvas, RectF::new(body.x, y + 20.0, body.w, 6.0), d.used_pct as f32 / 100.0, col, pal);
                    y += 34.0;
                }
            }
            let hw = (body.w - 6.0) * 0.5;
            let b1 = RectF::new(body.x, y + 4.0, hw, 28.0);
            paint_button(
                canvas,
                b1,
                if is_id { "Buka Explorer" } else { "Open Explorer" },
                pal.chip_bg,
                pal.text,
                None,
                7.0,
                10.5,
            );
            hits.push_hover(b1, FlyoutAction::TriggerFileExplorer, "st:exp");

            let b2 = RectF::new(b1.right() + 6.0, y + 4.0, hw, 28.0);
            paint_button(canvas, b2, "Storage Sense", RgbaColor::new(16, 185, 129, 0.20), pal.status_green, None, 7.0, 10.5);
            hits.push_hover(b2, FlyoutAction::SystemTarget("ms-settings:storagesense".into()), "st:sense");
            y + 38.0
        }
        ModulePopoverData::DeviceBattery { bt_enabled, devices } => {
            if devices.is_empty() {
                let msg = if *bt_enabled {
                    if is_id { "Tidak ada perangkat Bluetooth terhubung." } else { "No Bluetooth devices connected." }
                } else if is_id {
                    "Bluetooth sedang dimatikan."
                } else {
                    "Bluetooth is currently off."
                };
                paint_empty_text(canvas, RectF::new(body.x, y, body.w, 48.0), msg, pal);
                y += 54.0;
            } else {
                for d in devices {
                    let rr = RectF::new(body.x, y, body.w, 34.0);
                    paint_flyout_card(canvas, rr, pal, Some(8.0));
                    canvas.draw_text_ellipsis(
                        RectF::new(rr.x + 10.0, rr.y, rr.w - 68.0, rr.h),
                        &d.name,
                        TextStyle {
                            family: FontFamilyKind::Sans,
                            size: 11.5,
                            weight: 600,
                            color: pal.text,
                            align: TextAlign::Left,
                            valign: VAlign::Center,
                            no_wrap: true,
                            ..Default::default()
                        },
                    );
                    let pct_txt = d
                        .battery_pct
                        .map(|p| format!("{p}%"))
                        .unwrap_or_else(|| if is_id { "Aktif".into() } else { "Active".into() });
                    canvas.draw_text(
                        RectF::new(rr.right() - 56.0, rr.y, 46.0, rr.h),
                        &pct_txt,
                        TextStyle {
                            family: FontFamilyKind::Mono,
                            size: 11.0,
                            weight: 700,
                            color: pal.status_green,
                            align: TextAlign::Right,
                            valign: VAlign::Center,
                            no_wrap: true,
                            ..Default::default()
                        },
                    );
                    y += 39.0;
                }
            }
            let btn = RectF::new(body.x, y + 4.0, body.w, 28.0);
            paint_button(
                canvas,
                btn,
                if is_id { "Kelola Perangkat Bluetooth" } else { "Manage Bluetooth Devices" },
                pal.chip_bg,
                pal.text,
                None,
                7.0,
                10.5,
            );
            hits.push_hover(btn, FlyoutAction::SystemTarget("ms-settings:bluetooth".into()), "bt:mgr");
            y + 38.0
        }
        _ => y,
    }
}
