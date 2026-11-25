use crate::icons::{
    draw_fluent_calculator, draw_fluent_explorer, draw_fluent_settings, draw_fluent_terminal,
    draw_fluent_vscode,
};
use crate::model::{AppIconKind, DecodedAppBitmap, NavbarAppItem, NavbarIconTheme};
use base64::Engine;
use gili_core::color::RgbaColor;
use gili_native_gfx::{GfxCanvas, GradientStop, PointF, RectF};
use std::collections::HashMap;
use std::path::{Path, PathBuf};
use std::sync::{Mutex, OnceLock};

fn macos_icon_cache() -> &'static Mutex<HashMap<String, Option<DecodedAppBitmap>>> {
    static CACHE: OnceLock<Mutex<HashMap<String, Option<DecodedAppBitmap>>>> = OnceLock::new();
    CACHE.get_or_init(|| Mutex::new(HashMap::new()))
}

fn find_public_asset(rel: &str) -> Option<PathBuf> {
    if let Ok(exe) = std::env::current_exe() {
        for ancestor in exe.ancestors().skip(1).take(6) {
            let candidate = ancestor.join("public").join(rel);
            if candidate.is_file() {
                return Some(candidate);
            }
            let direct = ancestor.join(rel);
            if direct.is_file() {
                return Some(direct);
            }
        }
    }
    if let Ok(cwd) = std::env::current_dir() {
        for ancestor in cwd.ancestors().take(4) {
            let candidate = ancestor.join("public").join(rel);
            if candidate.is_file() {
                return Some(candidate);
            }
        }
    }
    None
}

pub fn decode_image_bytes_to_bgra(bytes: &[u8]) -> Option<DecodedAppBitmap> {
    let img = image::load_from_memory(bytes).ok()?.to_rgba8();
    let (w, h) = img.dimensions();
    if w == 0 || h == 0 {
        return None;
    }
    let mut bgra = Vec::with_capacity((w * h * 4) as usize);
    for px in img.pixels() {
        let a = px[3] as f32 / 255.0;
        let r = (px[0] as f32 * a).round().clamp(0.0, 255.0) as u8;
        let g = (px[1] as f32 * a).round().clamp(0.0, 255.0) as u8;
        let b = (px[2] as f32 * a).round().clamp(0.0, 255.0) as u8;
        bgra.push(b);
        bgra.push(g);
        bgra.push(r);
        bgra.push(px[3]);
    }
    Some(DecodedAppBitmap {
        width: w,
        height: h,
        bgra_premul: bgra,
    })
}

pub fn decode_icon_base64(raw: &str) -> Option<DecodedAppBitmap> {
    let trimmed = raw.trim();
    let payload = trimmed
        .split_once("base64,")
        .map(|(_, b)| b)
        .unwrap_or(trimmed);
    let bytes = base64::engine::general_purpose::STANDARD.decode(payload).ok()?;
    decode_image_bytes_to_bgra(&bytes)
}

pub fn load_macos_icon_bitmap(slug: &str) -> Option<DecodedAppBitmap> {
    let cache = macos_icon_cache();
    if let Ok(guard) = cache.lock() {
        if let Some(hit) = guard.get(slug) {
            return hit.clone();
        }
    }
    let rel = format!("icons/macos/{slug}.webp");
    let loaded = find_public_asset(&rel)
        .and_then(|p: PathBuf| std::fs::read(Path::new(&p)).ok())
        .and_then(|bytes| decode_image_bytes_to_bgra(&bytes));
    if let Ok(mut guard) = cache.lock() {
        guard.insert(slug.to_string(), loaded.clone());
    }
    loaded
}

pub fn resolve_macos_slug(app: &NavbarAppItem) -> Option<&'static str> {
    let hay = format!("{} {}", app.id, app.name).to_ascii_lowercase();
    if hay.contains("spotify") {
        return Some("spotify");
    }
    if hay.contains("discord") {
        return Some("discord");
    }
    if hay.contains("whatsapp") {
        return Some("whatsapp");
    }
    if hay.contains("vscode") || hay.contains("vs code") || hay.contains("visual studio code") {
        return Some("vscode");
    }
    if hay.contains("terminal") || hay.contains("powershell") || hay.contains("cmd") {
        return Some("terminal");
    }
    if hay.contains("settings") || hay.contains("pengaturan") || hay.contains("setelan") {
        return Some("settings");
    }
    if hay.contains("calc") || hay.contains("kalkulator") {
        return Some("calculator");
    }
    if hay.contains("brave") {
        return Some("brave");
    }
    if hay.contains("chrome") {
        return Some("chrome");
    }
    if hay.contains("edge") {
        return Some("edge");
    }
    if hay.contains("firefox") {
        return Some("firefox");
    }
    if hay.contains("explorer") || hay.contains("finder") {
        return Some("finder");
    }
    match app.icon_kind {
        AppIconKind::Generic => None,
        AppIconKind::Folder => Some("finder"),
        AppIconKind::Code => Some("vscode"),
        AppIconKind::Terminal => Some("terminal"),
        AppIconKind::Settings => Some("settings"),
        AppIconKind::Calculator => Some("calculator"),
        AppIconKind::Browser => Some("chrome"),
        AppIconKind::Spotify => Some("spotify"),
        AppIconKind::Discord => Some("discord"),
        AppIconKind::Whatsapp => Some("whatsapp"),
        AppIconKind::Brave => Some("brave"),
    }
}

pub fn is_styled_theme(theme: NavbarIconTheme) -> bool {
    !matches!(
        theme,
        NavbarIconTheme::Fluent | NavbarIconTheme::Windows | NavbarIconTheme::Ios
    )
}

/// Exact outer box size of the rendered icon matching `appIcons.tsx::AppIcon`.
pub fn artwork_box_size(icon_size: f32, max_artwork: f32, theme: NavbarIconTheme) -> f32 {
    match theme {
        NavbarIconTheme::Fluent => (icon_size * 0.55).round().max(13.0).min(max_artwork),
        NavbarIconTheme::Windows => (icon_size * 0.60).round().max(14.0).min(max_artwork),
        NavbarIconTheme::Ios => (icon_size * 0.70).round().max(17.0).min(max_artwork),
        _ => (icon_size * 0.70).round().max(18.0).min(max_artwork),
    }
}

fn linear_145(r: RectF) -> (PointF, PointF) {
    let rad = (145.0_f32 - 90.0).to_radians();
    let dx = rad.cos();
    let dy = rad.sin();
    let half = (r.w * dx.abs() + r.h * dy.abs()) * 0.5;
    (
        PointF::new(r.center_x() - dx * half, r.center_y() - dy * half),
        PointF::new(r.center_x() + dx * half, r.center_y() + dy * half),
    )
}

pub fn paint_themed_app_icon(
    canvas: &mut GfxCanvas<'_>,
    app: &NavbarAppItem,
    theme: NavbarIconTheme,
    cx: f32,
    cy: f32,
    icon_size: f32,
    max_artwork: f32,
    accent: RgbaColor,
    is_light: bool,
) {
    let box_sz = artwork_box_size(icon_size, max_artwork, theme);

    if theme == NavbarIconTheme::Ios {
        paint_ios_icon(canvas, app, cx, cy, box_sz);
        return;
    }

    if is_styled_theme(theme) {
        paint_styled_tile_icon(canvas, app, theme, cx, cy, box_sz, accent, is_light);
        return;
    }

    let use_win = theme == NavbarIconTheme::Windows;
    paint_resolved_glyph(canvas, app, cx, cy, box_sz, use_win, use_win);
}

fn paint_ios_icon(canvas: &mut GfxCanvas<'_>, app: &NavbarAppItem, cx: f32, cy: f32, size: f32) {
    let dest = RectF::new(cx - size * 0.5, cy - size * 0.5, size, size);
    if let Some(bmp) = resolve_macos_slug(app).and_then(load_macos_icon_bitmap) {
        canvas.draw_bitmap_bgra(dest, bmp.width, bmp.height, &bmp.bgra_premul, 1.0);
        return;
    }

    // Glossy Sequoia graphite squircle fallback matching `IOSSquircleWrapper`
    let r = (size * 0.225).round();
    let clipped = canvas.push_clip_rounded_rect(dest, r);
    canvas.fill_linear_gradient_rect(
        dest,
        PointF::new(dest.x, dest.y),
        PointF::new(dest.x, dest.bottom()),
        &[
            GradientStop { pos: 0.0, color: RgbaColor::rgb(61, 63, 70) },
            GradientStop { pos: 1.0, color: RgbaColor::rgb(32, 34, 39) },
        ],
    );
    canvas.fill_linear_gradient_rect(
        dest,
        PointF::new(dest.x, dest.y),
        PointF::new(dest.x, dest.bottom()),
        &[
            GradientStop { pos: 0.0, color: RgbaColor::new(255, 255, 255, 0.22) },
            GradientStop { pos: 0.45, color: RgbaColor::new(255, 255, 255, 0.04) },
            GradientStop { pos: 1.0, color: RgbaColor::new(0, 0, 0, 0.08) },
        ],
    );
    let inner = (size * 0.68).round().max(14.0);
    paint_resolved_glyph(canvas, app, cx, cy, inner, true, false);
    if clipped {
        canvas.pop_layer();
    }
    canvas.stroke_rounded_rect(dest.inset(0.5, 0.5), (r - 0.5).max(0.0), RgbaColor::new(255, 255, 255, 0.22), 1.0);
}

fn paint_styled_tile_icon(
    canvas: &mut GfxCanvas<'_>,
    app: &NavbarAppItem,
    theme: NavbarIconTheme,
    cx: f32,
    cy: f32,
    tile: f32,
    accent: RgbaColor,
    is_light: bool,
) {
    let rect = RectF::new((cx - tile * 0.5).round(), (cy - tile * 0.5).round(), tile, tile);
    let sq_r = (tile * 0.24).round().max(5.0);
    let radius = match theme {
        NavbarIconTheme::Circle => tile * 0.5,
        NavbarIconTheme::Retro => (tile * 0.08).round().max(2.0),
        _ => sq_r,
    };
    let inner_sz = (tile * if theme == NavbarIconTheme::Circle { 0.58 } else { 0.64 })
        .round()
        .max(11.0);

    // Outer drop shadow / neon glow
    match theme {
        NavbarIconTheme::Neon => {
            for (exp, a) in [(4.0, 0.05), (2.4, 0.08), (1.0, 0.13)] {
                let gr = RectF::new(rect.x - exp, rect.y - exp, rect.w + exp * 2.0, rect.h + exp * 2.0);
                canvas.fill_rounded_rect_excluding(gr, radius + exp * 0.6, rect, radius, accent.with_alpha(a));
            }
        }
        NavbarIconTheme::Sticker => {
            let sr = RectF::new(rect.x, rect.y + 2.0, rect.w, rect.h);
            let sc = if is_light { RgbaColor::new(15, 23, 42, 0.14) } else { RgbaColor::new(0, 0, 0, 0.55) };
            canvas.fill_rounded_rect_excluding(sr, radius, rect, radius, sc);
        }
        NavbarIconTheme::Glass | NavbarIconTheme::Tinted | NavbarIconTheme::Circle | NavbarIconTheme::Clay | NavbarIconTheme::Pastel | NavbarIconTheme::Contrast | NavbarIconTheme::Retro => {
            let sr = RectF::new(rect.x - 1.0, rect.y + 1.5, rect.w + 2.0, rect.h + 1.5);
            let sa = if is_light { 0.10 } else { 0.24 };
            canvas.fill_rounded_rect_excluding(sr, radius + 1.0, rect, radius, RgbaColor::new(0, 0, 0, sa));
        }
        _ => {}
    }

    let clipped = canvas.push_clip_rounded_rect(rect, radius);
    let (p0, p1) = linear_145(rect);
    let top_p = PointF::new(rect.x, rect.y);
    let bot_p = PointF::new(rect.x, rect.bottom());

    match theme {
        NavbarIconTheme::Glass => {
            let stops = if is_light {
                [
                    GradientStop { pos: 0.0, color: RgbaColor::new(255, 255, 255, 0.68) },
                    GradientStop { pos: 0.55, color: RgbaColor::new(255, 255, 255, 0.34) },
                    GradientStop { pos: 1.0, color: RgbaColor::new(235, 240, 250, 0.50) },
                ]
            } else {
                [
                    GradientStop { pos: 0.0, color: RgbaColor::new(255, 255, 255, 0.28) },
                    GradientStop { pos: 0.52, color: RgbaColor::new(255, 255, 255, 0.08) },
                    GradientStop { pos: 1.0, color: RgbaColor::new(255, 255, 255, 0.16) },
                ]
            };
            canvas.fill_linear_gradient_rect(rect, p0, p1, &stops);
            // Top 44% glossy specular band
            let sheen = RectF::new(rect.x, rect.y, rect.w, rect.h * 0.44);
            canvas.fill_linear_gradient_rect(
                sheen,
                PointF::new(sheen.x, sheen.y),
                PointF::new(sheen.x, sheen.bottom()),
                &[
                    GradientStop { pos: 0.0, color: RgbaColor::new(255, 255, 255, 0.36) },
                    GradientStop { pos: 1.0, color: RgbaColor::new(255, 255, 255, 0.0) },
                ],
            );
        }
        NavbarIconTheme::Monochrome => {
            let bg = if is_light { RgbaColor::new(0, 0, 0, 0.06) } else { RgbaColor::new(255, 255, 255, 0.08) };
            canvas.fill_rect(rect, bg);
        }
        NavbarIconTheme::Tinted => {
            let stops = if is_light {
                [
                    GradientStop { pos: 0.0, color: RgbaColor::rgb(39, 41, 50) },
                    GradientStop { pos: 1.0, color: RgbaColor::rgb(22, 24, 31) },
                ]
            } else {
                [
                    GradientStop { pos: 0.0, color: RgbaColor::rgb(27, 29, 37) },
                    GradientStop { pos: 1.0, color: RgbaColor::rgb(14, 16, 21) },
                ]
            };
            canvas.fill_linear_gradient_rect(rect, top_p, bot_p, &stops);
            canvas.fill_radial_gradient_rect(
                rect,
                PointF::new(rect.center_x(), rect.y + rect.h * 0.25),
                rect.w * 0.74,
                rect.h * 0.74,
                &[
                    GradientStop { pos: 0.0, color: accent.with_alpha(if is_light { 0.20 } else { 0.26 }) },
                    GradientStop { pos: 1.0, color: accent.with_alpha(0.0) },
                ],
            );
        }
        NavbarIconTheme::Circle => {
            let stops = if is_light {
                [
                    GradientStop { pos: 0.0, color: RgbaColor::WHITE },
                    GradientStop { pos: 1.0, color: RgbaColor::rgb(236, 238, 243) },
                ]
            } else {
                [
                    GradientStop { pos: 0.0, color: RgbaColor::new(255, 255, 255, 0.18) },
                    GradientStop { pos: 1.0, color: RgbaColor::new(255, 255, 255, 0.07) },
                ]
            };
            canvas.fill_linear_gradient_rect(rect, top_p, bot_p, &stops);
        }
        NavbarIconTheme::Retro => {
            canvas.fill_linear_gradient_rect(
                rect,
                top_p,
                bot_p,
                &[
                    GradientStop { pos: 0.0, color: RgbaColor::rgb(223, 223, 223) },
                    GradientStop { pos: 1.0, color: RgbaColor::rgb(192, 194, 200) },
                ],
            );
            canvas.fill_rect(RectF::new(rect.x + 1.0, rect.y + 1.0, rect.w - 2.0, 1.5), RgbaColor::WHITE);
            canvas.fill_rect(RectF::new(rect.x + 1.0, rect.y + 1.0, 1.5, rect.h - 2.0), RgbaColor::WHITE);
            canvas.fill_rect(RectF::new(rect.x + 1.0, rect.bottom() - 2.5, rect.w - 2.0, 1.5), RgbaColor::rgb(91, 94, 102));
            canvas.fill_rect(RectF::new(rect.right() - 2.5, rect.y + 1.0, 1.5, rect.h - 2.0), RgbaColor::rgb(91, 94, 102));
        }
        NavbarIconTheme::Neon => {
            let bg = if is_light { RgbaColor::rgb(17, 20, 32) } else { RgbaColor::rgb(9, 11, 18) };
            canvas.fill_rect(rect, bg);
            canvas.stroke_rounded_rect(rect.inset(2.0, 2.0), (radius - 2.0).max(0.0), accent.with_alpha(0.16), 2.0);
        }
        NavbarIconTheme::Clay => {
            let stops = if is_light {
                [
                    GradientStop { pos: 0.0, color: RgbaColor::rgb(247, 249, 252) },
                    GradientStop { pos: 1.0, color: RgbaColor::rgb(228, 232, 240) },
                ]
            } else {
                [
                    GradientStop { pos: 0.0, color: RgbaColor::rgb(39, 43, 56) },
                    GradientStop { pos: 1.0, color: RgbaColor::rgb(25, 28, 38) },
                ]
            };
            canvas.fill_linear_gradient_rect(rect, p0, p1, &stops);
        }
        NavbarIconTheme::Outline => {
            let bg = if is_light { RgbaColor::new(0, 0, 0, 0.02) } else { RgbaColor::new(255, 255, 255, 0.03) };
            canvas.fill_rect(rect, bg);
        }
        NavbarIconTheme::Pastel => {
            canvas.fill_rect(rect, RgbaColor::rgb(248, 250, 252));
            canvas.fill_linear_gradient_rect(
                rect,
                p0,
                p1,
                &[
                    GradientStop { pos: 0.0, color: RgbaColor::new(255, 255, 255, 0.92) },
                    GradientStop { pos: 1.0, color: accent.with_alpha(0.24) },
                ],
            );
        }
        NavbarIconTheme::Sticker => {
            canvas.fill_rect(rect, if is_light { RgbaColor::WHITE } else { RgbaColor::rgb(35, 39, 51) });
        }
        NavbarIconTheme::Contrast => {
            canvas.fill_rect(rect, if is_light { RgbaColor::rgb(10, 10, 13) } else { RgbaColor::rgb(248, 250, 252) });
        }
        _ => {}
    }

    // Render inner app glyph centered inside the tile
    let use_win = theme == NavbarIconTheme::Retro;
    paint_resolved_glyph(canvas, app, rect.center_x(), rect.center_y(), inner_sz, true, use_win);

    // Subtle color wash for Tinted theme (approximating CSS mix-blend-mode: color)
    if theme == NavbarIconTheme::Tinted {
        canvas.fill_rect(rect, accent.with_alpha(0.30));
    }

    if clipped {
        canvas.pop_layer();
    }

    // Tile border stroke
    let (border_color, border_w) = match theme {
        NavbarIconTheme::Glass => (
            if is_light { RgbaColor::new(255, 255, 255, 0.75) } else { RgbaColor::new(255, 255, 255, 0.28) },
            1.0,
        ),
        NavbarIconTheme::Monochrome => (
            if is_light { RgbaColor::new(0, 0, 0, 0.12) } else { RgbaColor::new(255, 255, 255, 0.14) },
            1.0,
        ),
        NavbarIconTheme::Tinted => (accent.with_alpha(0.42), 1.0),
        NavbarIconTheme::Circle => (
            if is_light { RgbaColor::new(0, 0, 0, 0.10) } else { RgbaColor::new(255, 255, 255, 0.20) },
            1.0,
        ),
        NavbarIconTheme::Retro => (RgbaColor::new(0, 0, 0, 0.50), 1.0),
        NavbarIconTheme::Neon => (accent, 1.5),
        NavbarIconTheme::Clay => (
            if is_light { RgbaColor::new(255, 255, 255, 0.70) } else { RgbaColor::new(255, 255, 255, 0.12) },
            1.0,
        ),
        NavbarIconTheme::Outline => (
            if is_light { RgbaColor::new(15, 23, 42, 0.28) } else { RgbaColor::new(255, 255, 255, 0.34) },
            1.5,
        ),
        NavbarIconTheme::Pastel => (accent.with_alpha(0.34), 1.0),
        NavbarIconTheme::Sticker => (
            if is_light { RgbaColor::new(15, 23, 42, 0.18) } else { RgbaColor::new(255, 255, 255, 0.22) },
            1.5,
        ),
        NavbarIconTheme::Contrast => (
            if is_light { RgbaColor::new(0, 0, 0, 0.90) } else { RgbaColor::new(255, 255, 255, 0.90) },
            1.5,
        ),
        _ => (RgbaColor::TRANSPARENT, 0.0),
    };
    if border_w > 0.0 {
        let half = border_w * 0.5;
        canvas.stroke_rounded_rect(rect.inset(half, half), (radius - half).max(0.0), border_color, border_w);
    }
    // Inset top 1px highlight on Glass/Tinted/Circle
    if matches!(theme, NavbarIconTheme::Glass | NavbarIconTheme::Tinted | NavbarIconTheme::Circle) {
        let hi_c = if theme == NavbarIconTheme::Tinted {
            accent.with_alpha(0.25)
        } else if is_light {
            RgbaColor::new(255, 255, 255, 0.70)
        } else {
            RgbaColor::new(255, 255, 255, 0.35)
        };
        canvas.fill_rect(
            RectF::new(rect.x + radius * 0.45, rect.y + 1.0, (rect.w - radius * 0.9).max(2.0), 1.0),
            hi_c,
        );
    }
}

pub fn paint_resolved_glyph(
    canvas: &mut GfxCanvas<'_>,
    app: &NavbarAppItem,
    cx: f32,
    cy: f32,
    size: f32,
    prefer_bitmap: bool,
    use_win11: bool,
) {
    if prefer_bitmap {
        if let Some(ref bmp) = app.bitmap {
            let dest = RectF::new(cx - size * 0.5, cy - size * 0.5, size, size);
            canvas.draw_bitmap_bgra(dest, bmp.width, bmp.height, &bmp.bgra_premul, 1.0);
            return;
        }
    }
    match app.icon_kind {
        AppIconKind::Folder => {
            if use_win11 {
                draw_win11_explorer(canvas, cx, cy, size);
            } else {
                draw_fluent_explorer(canvas, cx, cy, size);
            }
        }
        AppIconKind::Code => draw_fluent_vscode(canvas, cx, cy, size),
        AppIconKind::Terminal => {
            if use_win11 {
                draw_win11_terminal(canvas, cx, cy, size);
            } else {
                draw_fluent_terminal(canvas, cx, cy, size);
            }
        }
        AppIconKind::Settings => draw_fluent_settings(canvas, cx, cy, size),
        AppIconKind::Calculator => draw_fluent_calculator(canvas, cx, cy, size),
        AppIconKind::Generic | _ => {
            if let Some(ref bmp) = app.bitmap {
                let dest = RectF::new(cx - size * 0.5, cy - size * 0.5, size, size);
                canvas.draw_bitmap_bgra(dest, bmp.width, bmp.height, &bmp.bgra_premul, 1.0);
            } else {
                draw_generic_app_glyph(canvas, cx, cy, size);
            }
        }
    }
}

fn draw_generic_app_glyph(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, size: f32) {
    let s = size / 48.0;
    let ox = cx - size * 0.5;
    let oy = cy - size * 0.5;
    let body = RectF::new(ox + 5.0 * s, oy + 7.0 * s, 38.0 * s, 34.0 * s);
    c.fill_rounded_rect(body, 7.0 * s, RgbaColor::rgb(58, 66, 86));
    c.stroke_rounded_rect(body, 7.0 * s, RgbaColor::new(255, 255, 255, 0.22), 1.4 * s);
    let bar = RectF::new(ox + 5.0 * s, oy + 7.0 * s, 38.0 * s, 10.0 * s);
    c.fill_rounded_rect(bar, 5.0 * s, RgbaColor::rgb(82, 95, 124));
    for i in 0..3 {
        c.fill_circle(
            PointF::new(ox + (11.0 + i as f32 * 5.0) * s, oy + 12.0 * s),
            1.6 * s,
            RgbaColor::new(255, 255, 255, 0.72),
        );
    }
}

fn draw_win11_explorer(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, size: f32) {
    let s = size / 48.0;
    let ox = cx - size * 0.5;
    let oy = cy - size * 0.5;
    let back = RectF::new(ox + 5.0 * s, oy + 6.0 * s, 39.0 * s, 33.5 * s);
    c.fill_rounded_rect(back, 3.5 * s, RgbaColor::rgb(245, 130, 0));
    let doc = RectF::new(ox + 15.0 * s, oy + 11.0 * s, 19.0 * s, 15.0 * s);
    c.fill_rounded_rect(doc, 2.0 * s, RgbaColor::rgb(20, 160, 232));
    c.draw_line(
        PointF::new(ox + 18.0 * s, oy + 15.0 * s),
        PointF::new(ox + 30.0 * s, oy + 15.0 * s),
        RgbaColor::WHITE.with_alpha(0.9),
        1.6 * s,
        true,
    );
    let front = RectF::new(ox + 4.0 * s, oy + 15.0 * s, 40.0 * s, 25.0 * s);
    let clipped = c.push_clip_rounded_rect(front, 3.5 * s);
    c.fill_linear_gradient_rect(
        front,
        PointF::new(front.x, front.y),
        PointF::new(front.x, front.bottom()),
        &[
            GradientStop { pos: 0.0, color: RgbaColor::rgb(255, 224, 130) },
            GradientStop { pos: 1.0, color: RgbaColor::rgb(255, 179, 0) },
        ],
    );
    if clipped {
        c.pop_layer();
    }
}

fn draw_win11_terminal(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, size: f32) {
    let s = size / 48.0;
    let ox = cx - size * 0.5;
    let oy = cy - size * 0.5;
    let r = RectF::new(ox + 3.0 * s, oy + 6.0 * s, 42.0 * s, 36.0 * s);
    c.fill_rounded_rect(r, 8.0 * s, RgbaColor::rgb(28, 28, 31));
    c.stroke_rounded_rect(r, 8.0 * s, RgbaColor::rgb(58, 58, 60), 1.5 * s);
    c.draw_polyline(
        &[
            PointF::new(ox + 12.0 * s, oy + 16.0 * s),
            PointF::new(ox + 21.0 * s, oy + 24.0 * s),
            PointF::new(ox + 12.0 * s, oy + 32.0 * s),
        ],
        RgbaColor::rgb(74, 246, 38),
        3.5 * s,
        true,
        false,
    );
    c.draw_line(
        PointF::new(ox + 24.0 * s, oy + 32.0 * s),
        PointF::new(ox + 35.0 * s, oy + 32.0 * s),
        RgbaColor::WHITE,
        3.5 * s,
        true,
    );
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn generic_apps_do_not_map_to_finder_icon() {
        let generic = NavbarAppItem {
            id: "steam".into(),
            name: "Steam".into(),
            icon_kind: AppIconKind::Generic,
            bitmap: None,
            is_running: true,
            is_active: false,
            hwnd: Some(42),
        };
        assert_eq!(resolve_macos_slug(&generic), None);

        let explorer = NavbarAppItem {
            id: "explorer".into(),
            name: "File Explorer".into(),
            icon_kind: AppIconKind::Folder,
            bitmap: None,
            is_running: true,
            is_active: false,
            hwnd: Some(43),
        };
        assert_eq!(resolve_macos_slug(&explorer), Some("finder"));
    }
}
