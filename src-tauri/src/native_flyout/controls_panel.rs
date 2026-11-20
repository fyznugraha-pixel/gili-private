use crate::media_lyrics_store::MediaPayload;
use crate::native_d2d::{D2dCompositionSurface, LucideIcon, RectF, TextAlign};

use super::cache::FlyoutDataSnapshot;
use super::ui::{
    draw_icon_chip, draw_slider_pill, hovered, ts, FlyoutHitAction, FlyoutHitRegion, FlyoutPalette,
    FlyoutUiState,
};

pub fn render_quicksettings(
    surface: &mut D2dCompositionSurface,
    pal: &FlyoutPalette,
    ui: &FlyoutUiState,
    data: &FlyoutDataSnapshot,
    media: &MediaPayload,
    area: RectF,
    hits: &mut Vec<FlyoutHitRegion>,
) {
    let tiles: [(&str, &str, LucideIcon, bool, FlyoutHitAction); 6] = [
        ("Wi-Fi", if data.wifi_on { if data.wifi_ssid.is_empty() { "On" } else { &data.wifi_ssid } } else { "Off" }, LucideIcon::Wifi, data.wifi_on, FlyoutHitAction::ToggleWifi),
        ("Bluetooth", if data.bt_on { if data.bt_name.is_empty() { "On" } else { &data.bt_name } } else { "Off" }, LucideIcon::Bluetooth, data.bt_on, FlyoutHitAction::ToggleBluetooth),
        ("Airplane", if data.airplane_on { "On" } else { "Off" }, LucideIcon::Radio, data.airplane_on, FlyoutHitAction::ToggleAirplane),
        ("Saver", if data.battery_saver { "On" } else { "Off" }, LucideIcon::Flame, data.battery_saver, FlyoutHitAction::ToggleSaver),
        ("Night Light", if data.night_light { "On" } else { "Off" }, LucideIcon::Moon, data.night_light, FlyoutHitAction::ToggleNightLight),
        ("Hotspot", if data.hotspot_on { "On" } else { "Off" }, LucideIcon::Radio, data.hotspot_on, FlyoutHitAction::ToggleHotspot),
    ];

    let gap = 8.0f32;
    let tw = (area.w - gap * 2.0) / 3.0;
    let th = 58.0f32;
    for (i, (label, sub, icon, active, act)) in tiles.into_iter().enumerate() {
        let r = RectF::new(area.x + (i % 3) as f32 * (tw + gap), area.y + (i / 3) as f32 * (th + gap), tw, th);
        let bg = if active { pal.accent.with_alpha(0.22) } else if hovered(ui, r) { pal.chip_hover } else { pal.card };
        let bdr = if active { pal.accent.with_alpha(0.55) } else { pal.card_border };
        surface.draw_rounded_rect(r, 14.0, Some(bg), Some((bdr, 1.0)));
        surface.draw_lucide_icon(icon, RectF::new(r.x + 11.0, r.y + 10.0, 16.0, 16.0), if active { pal.accent } else { pal.fg }, 1.9);
        surface.draw_text(label, RectF::new(r.x + 10.0, r.y + 28.0, r.w - 20.0, 15.0), &ts(11.0, true, pal.fg, TextAlign::Left, true));
        surface.draw_text(sub, RectF::new(r.x + 10.0, r.y + 42.0, r.w - 20.0, 13.0), &ts(9.5, false, pal.sub, TextAlign::Left, true));
        hits.push(FlyoutHitRegion { rect: r, action: act, is_slider: false });
    }

    let vol_y = area.y + th * 2.0 + gap + 12.0;
    let vol_ratio = if data.muted { 0.0 } else { data.volume.clamp(0.0, 1.0) };
    let vol_ico = if data.muted || vol_ratio < 0.01 { LucideIcon::VolumeX } else { LucideIcon::Volume2 };
    let mix_btn = RectF::new(area.x + area.w - 34.0, vol_y, 34.0, 34.0);
    draw_slider_pill(surface, pal, RectF::new(area.x, vol_y, area.w - 78.0, 34.0), vol_ratio, vol_ico, Some(FlyoutHitAction::ToggleMute), FlyoutHitAction::SetVolume(vol_ratio), hits);
    surface.draw_text(&format!("{}%", (vol_ratio * 100.0).round() as u32), RectF::new(area.x + area.w - 74.0, vol_y, 36.0, 34.0), &ts(11.0, true, pal.sub, TextAlign::Right, false));
    draw_icon_chip(surface, pal, ui, mix_btn, 11.0, LucideIcon::Sliders, pal.fg);
    hits.push(FlyoutHitRegion { rect: mix_btn, action: FlyoutHitAction::SwitchTarget("volume"), is_slider: false });

    let br_y = vol_y + 42.0;
    let br_ratio = (data.brightness as f32 / 100.0).clamp(0.0, 1.0);
    draw_slider_pill(surface, pal, RectF::new(area.x, br_y, area.w - 42.0, 34.0), br_ratio, LucideIcon::Sun, None, FlyoutHitAction::SetBrightness(br_ratio), hits);
    surface.draw_text(&format!("{}%", data.brightness), RectF::new(area.x + area.w - 38.0, br_y, 36.0, 34.0), &ts(11.0, true, pal.sub, TextAlign::Right, false));

    let media_y = br_y + 46.0;
    if !media.title.trim().is_empty() && media_y + 92.0 < area.y + area.h - 42.0 {
        let mc = RectF::new(area.x, media_y, area.w, 108.0);
        surface.draw_rounded_rect(mc, 16.0, Some(pal.card), Some((pal.card_border, 1.0)));
        let art = RectF::new(mc.x + 12.0, mc.y + 12.0, 48.0, 48.0);
        let key = format!("qs_media:{}:{}", media.title, media.artist);
        let drew = media.thumbnail.as_deref().is_some_and(|t| surface.draw_cached_image_rounded(&key, t, art, 10.0).is_some());
        if !drew {
            surface.draw_rounded_rect(art, 10.0, Some(pal.chip), None);
            surface.draw_lucide_icon(LucideIcon::Music2, art.inset(13.0, 13.0), pal.sub, 1.9);
        }
        surface.draw_text(&media.title, RectF::new(mc.x + 70.0, mc.y + 14.0, mc.w - 82.0, 20.0), &ts(13.0, true, pal.fg, TextAlign::Left, true));
        surface.draw_text(&media.artist, RectF::new(mc.x + 70.0, mc.y + 34.0, mc.w - 82.0, 16.0), &ts(11.0, false, pal.sub, TextAlign::Left, true));

        let cx = mc.x + mc.w * 0.5;
        let cy = mc.y + 68.0;
        let prev_r = RectF::new(cx - 64.0, cy, 32.0, 32.0);
        let play_r = RectF::new(cx - 18.0, cy - 2.0, 36.0, 36.0);
        let next_r = RectF::new(cx + 32.0, cy, 32.0, 32.0);
        draw_icon_chip(surface, pal, ui, prev_r, 10.0, LucideIcon::SkipBack, pal.fg);
        surface.draw_rounded_rect(play_r, 12.0, Some(pal.accent), None);
        surface.draw_lucide_icon(if media.is_playing { LucideIcon::Pause } else { LucideIcon::Play }, play_r.inset(10.0, 10.0), pal.accent_fg, 2.0);
        draw_icon_chip(surface, pal, ui, next_r, 10.0, LucideIcon::SkipForward, pal.fg);
        hits.push(FlyoutHitRegion { rect: prev_r, action: FlyoutHitAction::MediaAction("prev"), is_slider: false });
        hits.push(FlyoutHitRegion { rect: play_r, action: FlyoutHitAction::MediaAction("toggle"), is_slider: false });
        hits.push(FlyoutHitRegion { rect: next_r, action: FlyoutHitAction::MediaAction("next"), is_slider: false });
    }

    let fy = area.y + area.h - 36.0;
    surface.draw_line(area.x, fy - 4.0, area.x + area.w, fy - 4.0, pal.card_border, 1.0, false);
    let (chg, pct) = data.battery.unwrap_or((false, 100));
    let bw = surface.draw_battery_capsule(area.x + 2.0, fy + 13.0, pct, chg, pal.light);
    surface.draw_text(&format!("{pct}%"), RectF::new(area.x + 8.0 + bw, fy + 6.0, 48.0, 24.0), &ts(11.5, true, pal.fg, TextAlign::Left, false));
    let set_r = RectF::new(area.x + area.w - 32.0, fy + 2.0, 32.0, 32.0);
    draw_icon_chip(surface, pal, ui, set_r, 10.0, LucideIcon::Settings, pal.sub);
    hits.push(FlyoutHitRegion { rect: set_r, action: FlyoutHitAction::OpenWinSettings("ms-settings:"), is_slider: false });
}

pub fn render_volume(
    surface: &mut D2dCompositionSurface,
    pal: &FlyoutPalette,
    ui: &FlyoutUiState,
    data: &FlyoutDataSnapshot,
    area: RectF,
    hits: &mut Vec<FlyoutHitRegion>,
) {
    let back_r = RectF::new(area.x, area.y, 32.0, 32.0);
    draw_icon_chip(surface, pal, ui, back_r, 16.0, LucideIcon::ChevronLeft, pal.sub);
    hits.push(FlyoutHitRegion { rect: back_r, action: FlyoutHitAction::SwitchTarget("quicksettings"), is_slider: false });
    surface.draw_text("Sound Output & Mixer", RectF::new(area.x + 42.0, area.y, area.w - 42.0, 32.0), &ts(14.5, true, pal.fg, TextAlign::Left, true));

    let vol_y = area.y + 42.0;
    let vol_ratio = if data.muted { 0.0 } else { data.volume.clamp(0.0, 1.0) };
    let vol_ico = if data.muted || vol_ratio < 0.01 { LucideIcon::VolumeX } else { LucideIcon::Volume2 };
    draw_slider_pill(surface, pal, RectF::new(area.x, vol_y, area.w - 44.0, 34.0), vol_ratio, vol_ico, Some(FlyoutHitAction::ToggleMute), FlyoutHitAction::SetVolume(vol_ratio), hits);
    surface.draw_text(&format!("{}%", (vol_ratio * 100.0).round() as u32), RectF::new(area.x + area.w - 40.0, vol_y, 38.0, 34.0), &ts(11.5, true, pal.fg, TextAlign::Right, false));

    let mut cy = vol_y + 46.0;
    surface.draw_text("OUTPUT DEVICES", RectF::new(area.x + 2.0, cy, area.w, 16.0), &ts(10.0, true, pal.dim, TextAlign::Left, false));
    cy += 20.0;
    for ep in data.endpoints.iter().take(4) {
        let r = RectF::new(area.x, cy, area.w, 40.0);
        let bg = if ep.is_default { pal.accent.with_alpha(0.16) } else if hovered(ui, r) { pal.chip_hover } else { pal.card };
        let bdr = if ep.is_default { pal.accent.with_alpha(0.45) } else { pal.card_border };
        surface.draw_rounded_rect(r, 11.0, Some(bg), Some((bdr, 1.0)));
        surface.draw_lucide_icon(LucideIcon::Volume2, RectF::new(r.x + 10.0, r.y + 12.0, 16.0, 16.0), if ep.is_default { pal.accent } else { pal.sub }, 1.9);
        surface.draw_text(&ep.name, RectF::new(r.x + 34.0, r.y + 4.0, r.w - 64.0, 17.0), &ts(12.0, true, pal.fg, TextAlign::Left, true));
        surface.draw_text(&ep.desc, RectF::new(r.x + 34.0, r.y + 21.0, r.w - 64.0, 14.0), &ts(10.0, false, pal.sub, TextAlign::Left, true));
        if ep.is_default {
            surface.draw_lucide_icon(LucideIcon::Check, RectF::new(r.x + r.w - 26.0, r.y + 12.0, 16.0, 16.0), pal.accent, 2.2);
        }
        hits.push(FlyoutHitRegion { rect: r, action: FlyoutHitAction::SelectAudioEndpoint(ep.id.clone()), is_slider: false });
        cy += 44.0;
    }

    cy += 6.0;
    surface.draw_text("APP VOLUME MIXER", RectF::new(area.x + 2.0, cy, area.w, 16.0), &ts(10.0, true, pal.dim, TextAlign::Left, false));
    cy += 20.0;
    if data.audio_sessions.is_empty() {
        surface.draw_text("No active audio sessions", RectF::new(area.x, cy + 12.0, area.w, 24.0), &ts(11.5, false, pal.sub, TextAlign::Center, false));
        return;
    }
    for s in &data.audio_sessions {
        if cy + 38.0 > area.y + area.h { break; }
        let row = RectF::new(area.x, cy, area.w, 36.0);
        surface.draw_rounded_rect(row, 10.0, Some(pal.card), Some((pal.card_border, 1.0)));
        let mute_r = RectF::new(row.x + 6.0, row.y + 6.0, 24.0, 24.0);
        let muted = s.muted || s.volume <= 0.005;
        draw_icon_chip(surface, pal, ui, mute_r, 7.0, if muted { LucideIcon::VolumeX } else { LucideIcon::Volume2 }, if muted { pal.danger_fg } else { pal.fg });
        hits.push(FlyoutHitRegion { rect: mute_r, action: FlyoutHitAction::AppMute { pid: s.pid, name: s.name.clone() }, is_slider: false });

        let name = s.name.strip_suffix(".exe").or_else(|| s.name.strip_suffix(".EXE")).unwrap_or(&s.name);
        surface.draw_text(name, RectF::new(row.x + 35.0, row.y, 76.0, 36.0), &ts(11.5, true, pal.fg, TextAlign::Left, true));
        let ratio = if muted { 0.0 } else { s.volume.clamp(0.0, 1.0) };
        let sl_r = RectF::new(row.x + 115.0, row.y + 8.0, (row.w - 160.0).max(56.0), 20.0);
        let trk = RectF::new(sl_r.x, sl_r.y + 7.5, sl_r.w, 5.0);
        surface.draw_rounded_rect(trk, 2.5, Some(pal.track), None);
        if ratio > 0.01 {
            surface.draw_rounded_rect(RectF::new(trk.x, trk.y, (trk.w * ratio).max(5.0), 5.0), 2.5, Some(pal.accent), None);
        }
        surface.draw_ellipse(trk.x + trk.w * ratio, sl_r.y + 10.0, 5.5, 5.5, Some(pal.fg), None);
        hits.push(FlyoutHitRegion { rect: sl_r, action: FlyoutHitAction::AppVolume { pid: s.pid, name: s.name.clone(), volume: ratio }, is_slider: true });
        surface.draw_text(&format!("{}%", (ratio * 100.0).round() as u32), RectF::new(row.x + row.w - 40.0, row.y, 34.0, 36.0), &ts(10.5, false, pal.sub, TextAlign::Right, false));
        cy += 40.0;
    }
}
