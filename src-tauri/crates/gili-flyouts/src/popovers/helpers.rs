use crate::model::{
    FlyoutAction, FlyoutHitMap, FlyoutUiRuntime, ModulePopoverId, ModuleViewMode,
};
use crate::theme::FlyoutPalette;
use gili_core::color::RgbaColor;
use gili_core::i18n::Language;
use gili_native_gfx::{FontFamilyKind, GfxCanvas, RectF, TextAlign, TextStyle, VAlign};

pub fn paint_popover_header(
    canvas: &mut GfxCanvas<'_>,
    inner: RectF,
    title: &str,
    module_id: ModulePopoverId,
    view_mode: ModuleViewMode,
    lang: Language,
    pal: &FlyoutPalette,
    ui: &FlyoutUiRuntime,
    hits: &mut FlyoutHitMap,
) -> f32 {
    let is_id = lang == Language::Id;
    let sw_w = if is_id { 94.0 } else { 78.0 };
    let sw_r = RectF::new(inner.right() - sw_w, inner.y, sw_w, 22.0);
    canvas.fill_rounded_rect(sw_r, 7.0, pal.subtle_bg);
    canvas.stroke_rounded_rect(sw_r.inset(0.5, 0.5), 6.5, pal.border, 1.0);

    let half_w = (sw_w - 4.0) * 0.5;
    let icon_r = RectF::new(sw_r.x + 2.0, sw_r.y + 2.0, half_w, sw_r.h - 4.0);
    let pill_r = RectF::new(icon_r.right(), sw_r.y + 2.0, half_w, sw_r.h - 4.0);

    let is_compact = view_mode == ModuleViewMode::Compact;
    if is_compact {
        canvas.fill_rounded_rect(icon_r, 5.0, pal.accent);
    } else if ui.is_hovered("pop:view:compact") {
        canvas.fill_rounded_rect(icon_r, 5.0, pal.item_hover);
    }
    if !is_compact {
        canvas.fill_rounded_rect(pill_r, 5.0, pal.accent);
    } else if ui.is_hovered("pop:view:full") {
        canvas.fill_rounded_rect(pill_r, 5.0, pal.item_hover);
    }

    canvas.draw_text(
        icon_r,
        if is_id { "Ikon" } else { "Icon" },
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 9.5,
            weight: 600,
            color: if is_compact { pal.accent_text } else { pal.text_2 },
            align: TextAlign::Center,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        },
    );
    canvas.draw_text(
        pill_r,
        if is_id { "Panjang" } else { "Pill" },
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 9.5,
            weight: 600,
            color: if !is_compact { pal.accent_text } else { pal.text_2 },
            align: TextAlign::Center,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        },
    );
    hits.push_hover(
        icon_r,
        FlyoutAction::SwitchModuleView {
            module_id,
            view: ModuleViewMode::Compact,
        },
        "pop:view:compact",
    );
    hits.push_hover(
        pill_r,
        FlyoutAction::SwitchModuleView {
            module_id,
            view: ModuleViewMode::Full,
        },
        "pop:view:full",
    );

    canvas.draw_text_ellipsis(
        RectF::new(inner.x, inner.y, (sw_r.x - inner.x - 8.0).max(20.0), 22.0),
        title,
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

    let sep_y = inner.y + 28.0;
    canvas.fill_rect(RectF::new(inner.x, sep_y, inner.w, 1.0), pal.separator);
    sep_y + 9.0
}

pub fn paint_button(
    canvas: &mut GfxCanvas<'_>,
    rect: RectF,
    label: &str,
    bg: RgbaColor,
    fg: RgbaColor,
    border: Option<RgbaColor>,
    radius: f32,
    font_size: f32,
) {
    canvas.fill_rounded_rect(rect, radius, bg);
    if let Some(bd) = border {
        canvas.stroke_rounded_rect(rect.inset(0.5, 0.5), (radius - 0.5).max(0.0), bd, 1.0);
    }
    canvas.draw_text_ellipsis(
        rect.inset(6.0, 0.0),
        label,
        TextStyle {
            family: FontFamilyKind::Sans,
            size: font_size,
            weight: 600,
            color: fg,
            align: TextAlign::Center,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        },
    );
}

pub fn paint_input_box(
    canvas: &mut GfxCanvas<'_>,
    rect: RectF,
    value: &str,
    placeholder: &str,
    input_id: &str,
    pal: &FlyoutPalette,
    ui: &FlyoutUiRuntime,
    hits: &mut FlyoutHitMap,
    mono: bool,
) {
    let focused = ui.active_input_id.as_deref() == Some(input_id);
    canvas.fill_rounded_rect(rect, 8.0, pal.control_bg);
    canvas.stroke_rounded_rect(
        rect.inset(0.5, 0.5),
        7.5,
        if focused { pal.accent } else { pal.control_border },
        if focused { 1.3 } else { 1.0 },
    );
    let shown = if !value.is_empty() && focused {
        format!("{value}|")
    } else if !value.is_empty() {
        value.to_string()
    } else if focused {
        "|".into()
    } else {
        placeholder.into()
    };
    canvas.draw_text_ellipsis(
        rect.inset(8.0, 0.0),
        &shown,
        TextStyle {
            family: if mono { FontFamilyKind::Mono } else { FontFamilyKind::Sans },
            size: 11.0,
            weight: 400,
            color: if !value.is_empty() || focused { pal.text } else { pal.text_muted },
            align: TextAlign::Left,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        },
    );
    hits.push(rect, FlyoutAction::FocusInput(input_id.into()));
}

pub fn paint_progress_bar(
    canvas: &mut GfxCanvas<'_>,
    rect: RectF,
    ratio_01: f32,
    fill_color: RgbaColor,
    pal: &FlyoutPalette,
) {
    let r = rect.h * 0.5;
    canvas.fill_rounded_rect(rect, r, pal.slider_track);
    let fw = (rect.w * ratio_01.clamp(0.0, 1.0)).max(if ratio_01 > 0.01 { rect.h } else { 0.0 });
    if fw > 0.5 {
        canvas.fill_rounded_rect(RectF::new(rect.x, rect.y, fw.min(rect.w), rect.h), r, fill_color);
    }
}

pub fn paint_empty_text(canvas: &mut GfxCanvas<'_>, rect: RectF, msg: &str, pal: &FlyoutPalette) {
    canvas.draw_text_ellipsis(
        rect,
        msg,
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 11.0,
            weight: 400,
            color: pal.text_muted,
            align: TextAlign::Center,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        },
    );
}

pub fn normalize_number_input(raw: &str) -> String {
    let bytes = raw.as_bytes();
    let mut out = String::with_capacity(raw.len());
    let mut i = 0;
    while i < bytes.len() {
        if bytes[i] == b',' {
            let prev_digit = i > 0 && bytes[i - 1].is_ascii_digit();
            let leading_zero = i > 0
                && bytes[i - 1] == b'0'
                && (i < 2 || !bytes[i - 2].is_ascii_digit());
            let next_3_digits = i + 3 < bytes.len()
                && bytes[i + 1].is_ascii_digit()
                && bytes[i + 2].is_ascii_digit()
                && bytes[i + 3].is_ascii_digit()
                && (i + 4 >= bytes.len() || !bytes[i + 4].is_ascii_digit());
            if prev_digit && !leading_zero && next_3_digits {
                // Thousands separator (e.g. 1,000 or 1,000,000) -> strip comma
                i += 1;
                continue;
            }
            out.push('.');
            i += 1;
        } else {
            let ch = raw[i..].chars().next().unwrap();
            out.push(ch);
            i += ch.len_utf8();
        }
    }
    out
}

pub fn evaluate_calc_expression(raw: &str) -> Option<f64> {
    let s = normalize_number_input(raw.trim())
        .replace('×', "*")
        .replace('÷', "/");
    if s.is_empty() {
        return None;
    }
    let tokens = tokenize_math(&s)?;
    let mut pos = 0usize;
    let val = parse_expr(&tokens, &mut pos)?;
    if pos == tokens.len() && val.is_finite() {
        Some(val)
    } else {
        None
    }
}

#[derive(Debug, Clone, Copy)]
enum MathTok {
    Num(f64),
    Plus,
    Minus,
    Mul,
    Div,
    Percent,
    Of,
    LParen,
    RParen,
}

fn tokenize_math(s: &str) -> Option<Vec<MathTok>> {
    let mut out = Vec::new();
    let bytes = s.as_bytes();
    let mut i = 0;
    while i < bytes.len() {
        let b = bytes[i];
        if b.is_ascii_whitespace() {
            i += 1;
            continue;
        }
        if b.is_ascii_digit() || b == b'.' {
            let start = i;
            while i < bytes.len() && (bytes[i].is_ascii_digit() || bytes[i] == b'.') {
                i += 1;
            }
            if i < bytes.len() && (bytes[i] == b'e' || bytes[i] == b'E') {
                let exp_mark = i;
                i += 1;
                if i < bytes.len() && (bytes[i] == b'+' || bytes[i] == b'-') {
                    i += 1;
                }
                let exp_digits_start = i;
                while i < bytes.len() && bytes[i].is_ascii_digit() {
                    i += 1;
                }
                if i == exp_digits_start {
                    i = exp_mark;
                }
            }
            let v: f64 = s[start..i].parse().ok()?;
            if !v.is_finite() {
                return None;
            }
            out.push(MathTok::Num(v));
            continue;
        }
        if b.is_ascii_alphabetic() {
            let start = i;
            while i < bytes.len() && bytes[i].is_ascii_alphabetic() {
                i += 1;
            }
            let word = &s[start..i];
            if word.eq_ignore_ascii_case("of") || word.eq_ignore_ascii_case("dari") {
                out.push(MathTok::Of);
                continue;
            }
            return None;
        }
        let tok = match b {
            b'+' => MathTok::Plus,
            b'-' => MathTok::Minus,
            b'*' => MathTok::Mul,
            b'/' => MathTok::Div,
            b'%' => MathTok::Percent,
            b'(' => MathTok::LParen,
            b')' => MathTok::RParen,
            _ => return None,
        };
        out.push(tok);
        i += 1;
    }
    Some(out)
}

fn parse_expr(toks: &[MathTok], pos: &mut usize) -> Option<f64> {
    let mut v = parse_term(toks, pos)?;
    while *pos < toks.len() {
        match toks[*pos] {
            MathTok::Plus => {
                *pos += 1;
                v += parse_term(toks, pos)?;
            }
            MathTok::Minus => {
                *pos += 1;
                v -= parse_term(toks, pos)?;
            }
            _ => break,
        }
    }
    Some(v)
}

fn parse_term(toks: &[MathTok], pos: &mut usize) -> Option<f64> {
    let mut v = parse_factor(toks, pos)?;
    while *pos < toks.len() {
        match toks[*pos] {
            MathTok::Mul => {
                *pos += 1;
                v *= parse_factor(toks, pos)?;
            }
            MathTok::Div => {
                *pos += 1;
                let rhs = parse_factor(toks, pos)?;
                if rhs == 0.0 {
                    return None;
                }
                v /= rhs;
            }
            _ => break,
        }
    }
    Some(v)
}

fn parse_factor(toks: &[MathTok], pos: &mut usize) -> Option<f64> {
    if *pos >= toks.len() {
        return None;
    }
    let mut val = match toks[*pos] {
        MathTok::Num(n) => {
            *pos += 1;
            n
        }
        MathTok::Minus => {
            *pos += 1;
            -parse_factor(toks, pos)?
        }
        MathTok::Plus => {
            *pos += 1;
            parse_factor(toks, pos)?
        }
        MathTok::LParen => {
            *pos += 1;
            let inner = parse_expr(toks, pos)?;
            if *pos < toks.len() && matches!(toks[*pos], MathTok::RParen) {
                *pos += 1;
                inner
            } else {
                return None;
            }
        }
        _ => return None,
    };
    while *pos < toks.len() && matches!(toks[*pos], MathTok::Percent) {
        *pos += 1;
        val /= 100.0;
        if *pos < toks.len() && matches!(toks[*pos], MathTok::Of) {
            *pos += 1;
            val *= parse_factor(toks, pos)?;
        }
    }
    Some(val)
}

pub fn format_calc_number(val: f64) -> String {
    if !val.is_finite() {
        return "—".to_string();
    }
    if val == 0.0 || val.abs() < 1e-15 {
        return "0".to_string();
    }
    let abs = val.abs();
    if abs >= 1e14 || abs < 1e-6 {
        let raw = format!("{val:.6e}");
        if let Some((mant, exp)) = raw.split_once('e') {
            let m = mant.trim_end_matches('0').trim_end_matches('.');
            return format!("{m}e{exp}");
        }
        return raw;
    }
    if (val - val.round()).abs() < 1e-9 {
        format!("{}", val.round() as i64)
    } else {
        let s = format!("{val:.6}");
        let trimmed = s.trim_end_matches('0').trim_end_matches('.');
        if trimmed == "-0" || trimmed.is_empty() {
            "0".to_string()
        } else {
            trimmed.to_string()
        }
    }
}

pub fn convert_unit_value(cat: &str, amount: f64, from: &str, to: &str) -> f64 {
    match cat {
        "currency" => {
            let rate = |c: &str| match c {
                "USD" => 1.0,
                "IDR" => 16200.0,
                "EUR" => 0.92,
                "SGD" => 1.34,
                "JPY" => 154.0,
                "MYR" => 4.45,
                "GBP" => 0.79,
                "AUD" => 1.53,
                "CNY" => 7.25,
                "KRW" => 1390.0,
                _ => 1.0,
            };
            (amount / rate(from)) * rate(to)
        }
        "length" => {
            let to_m = |u: &str| match u {
                "mm" => 0.001,
                "cm" => 0.01,
                "m" => 1.0,
                "km" => 1000.0,
                "in" => 0.0254,
                "ft" => 0.3048,
                "yd" => 0.9144,
                "mi" => 1609.344,
                _ => 1.0,
            };
            (amount * to_m(from)) / to_m(to)
        }
        "weight" => {
            let to_g = |u: &str| match u {
                "mg" => 0.001,
                "g" => 1.0,
                "kg" => 1000.0,
                "ton" => 1_000_000.0,
                "oz" => 28.3495,
                "lb" => 453.592,
                _ => 1.0,
            };
            (amount * to_g(from)) / to_g(to)
        }
        "temp" => match (from, to) {
            ("C", "F") => amount * 9.0 / 5.0 + 32.0,
            ("F", "C") => (amount - 32.0) * 5.0 / 9.0,
            _ => amount,
        },
        _ => amount,
    }
}
