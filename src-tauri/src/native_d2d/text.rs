use windows::core::HSTRING;
use windows::Win32::Graphics::Direct2D::Common::D2D_POINT_2F;
use windows::Win32::Graphics::Direct2D::D2D1_DRAW_TEXT_OPTIONS_CLIP;
use windows::Win32::Graphics::DirectWrite::{
    IDWriteTextFormat, IDWriteTextLayout, DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_NORMAL,
    DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_PARAGRAPH_ALIGNMENT_CENTER,
    DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_TEXT_ALIGNMENT_TRAILING,
    DWRITE_TEXT_METRICS, DWRITE_TRIMMING, DWRITE_TRIMMING_GRANULARITY_CHARACTER,
    DWRITE_WORD_WRAPPING_NO_WRAP,
};

use super::primitives::{RectF, Rgba};
use super::surface::D2dCompositionSurface;

#[derive(Clone, Copy, Debug, PartialEq, Eq, Default)]
pub enum TextAlign {
    #[default]
    Left,
    Center,
    Right,
}

#[derive(Clone, Copy, Debug)]
pub struct TextStyle<'a> {
    pub font_family: &'a str,
    pub font_size: f32,
    pub bold: bool,
    pub color: Rgba,
    pub align: TextAlign,
    pub ellipsis: bool,
}

impl Default for TextStyle<'static> {
    fn default() -> Self {
        Self {
            font_family: "Segoe UI",
            font_size: 13.0,
            bold: false,
            color: Rgba::WHITE,
            align: TextAlign::Left,
            ellipsis: true,
        }
    }
}

impl D2dCompositionSurface {
    pub fn draw_text(&self, text: &str, rect: RectF, style: &TextStyle<'_>) {
        if text.is_empty() || rect.w <= 0.0 || rect.h <= 0.0 {
            return;
        }
        let Some(layout) = self.build_text_layout(text, rect.w, rect.h, style) else {
            return;
        };
        unsafe {
            if let Ok(brush) = self
                .d2d_ctx
                .CreateSolidColorBrush(&style.color.to_d2d(), None)
            {
                let origin = D2D_POINT_2F { x: rect.x, y: rect.y };
                self.d2d_ctx.DrawTextLayout(
                    origin,
                    &layout,
                    &brush,
                    D2D1_DRAW_TEXT_OPTIONS_CLIP,
                );
            }
        }
    }

    pub fn measure_text_width(&self, text: &str, style: &TextStyle<'_>) -> f32 {
        if text.is_empty() {
            return 0.0;
        }
        let no_ellipsis = TextStyle {
            ellipsis: false,
            align: TextAlign::Left,
            ..*style
        };
        let Some(layout) = self.build_text_layout(text, 4096.0, 256.0, &no_ellipsis) else {
            return 0.0;
        };
        let mut metrics = DWRITE_TEXT_METRICS::default();
        unsafe {
            if layout.GetMetrics(&mut metrics).is_ok() {
                metrics.widthIncludingTrailingWhitespace
            } else {
                0.0
            }
        }
    }

    fn build_text_layout(
        &self,
        text: &str,
        max_w: f32,
        max_h: f32,
        style: &TextStyle<'_>,
    ) -> Option<IDWriteTextLayout> {
        let family = HSTRING::from(style.font_family);
        let locale = HSTRING::from("en-us");
        let weight = if style.bold {
            DWRITE_FONT_WEIGHT_BOLD
        } else {
            DWRITE_FONT_WEIGHT_NORMAL
        };
        let format: IDWriteTextFormat = unsafe {
            self.dwrite()
                .CreateTextFormat(
                    &family,
                    None,
                    weight,
                    DWRITE_FONT_STYLE_NORMAL,
                    DWRITE_FONT_STRETCH_NORMAL,
                    style.font_size.max(1.0),
                    &locale,
                )
                .ok()?
        };

        let alignment = match style.align {
            TextAlign::Left => DWRITE_TEXT_ALIGNMENT_LEADING,
            TextAlign::Center => DWRITE_TEXT_ALIGNMENT_CENTER,
            TextAlign::Right => DWRITE_TEXT_ALIGNMENT_TRAILING,
        };
        unsafe {
            let _ = format.SetTextAlignment(alignment);
            let _ = format.SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            if style.ellipsis {
                let _ = format.SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
                if let Ok(sign) = self.dwrite().CreateEllipsisTrimmingSign(&format) {
                    let trimming = DWRITE_TRIMMING {
                        granularity: DWRITE_TRIMMING_GRANULARITY_CHARACTER,
                        delimiter: 0,
                        delimiterCount: 0,
                    };
                    let _ = format.SetTrimming(&trimming, &sign);
                }
            }
            let wide: Vec<u16> = text.encode_utf16().collect();
            self.dwrite()
                .CreateTextLayout(&wide, &format, max_w.max(1.0), max_h.max(1.0))
                .ok()
        }
    }
}
