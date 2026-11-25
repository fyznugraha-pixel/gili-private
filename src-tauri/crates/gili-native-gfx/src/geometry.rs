use gili_core::color::RgbaColor;

#[derive(Debug, Clone, Copy, Default, PartialEq)]
pub struct PointF {
    pub x: f32,
    pub y: f32,
}

impl PointF {
    pub const fn new(x: f32, y: f32) -> Self {
        Self { x, y }
    }
}

#[derive(Debug, Clone, Copy, Default, PartialEq)]
pub struct SizeF {
    pub w: f32,
    pub h: f32,
}

impl SizeF {
    pub const fn new(w: f32, h: f32) -> Self {
        Self { w, h }
    }
}

#[derive(Debug, Clone, Copy, Default, PartialEq)]
pub struct RectF {
    pub x: f32,
    pub y: f32,
    pub w: f32,
    pub h: f32,
}

impl RectF {
    pub const fn new(x: f32, y: f32, w: f32, h: f32) -> Self {
        Self { x, y, w, h }
    }

    pub fn right(self) -> f32 {
        self.x + self.w
    }

    pub fn bottom(self) -> f32 {
        self.y + self.h
    }

    pub fn center_x(self) -> f32 {
        self.x + self.w * 0.5
    }

    pub fn center_y(self) -> f32 {
        self.y + self.h * 0.5
    }

    pub fn inset(self, pad_x: f32, pad_y: f32) -> Self {
        Self {
            x: self.x + pad_x,
            y: self.y + pad_y,
            w: (self.w - pad_x * 2.0).max(0.0),
            h: (self.h - pad_y * 2.0).max(0.0),
        }
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub enum TextAlign {
    #[default]
    Left,
    Center,
    Right,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub enum VAlign {
    Top,
    #[default]
    Center,
    Bottom,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub enum FontFamilyKind {
    #[default]
    Sans,
    Serif,
    Mono,
}

#[derive(Debug, Clone, Copy)]
pub struct TextStyle {
    pub family: FontFamilyKind,
    pub size: f32,
    pub weight: u32,
    pub color: RgbaColor,
    pub align: TextAlign,
    pub valign: VAlign,
    pub tabular_nums: bool,
    /// Letter spacing in CSS em units (e.g. -0.05 for tracking-[-0.05em], 0.14 for tracking-[0.14em])
    pub tracking_em: f32,
    pub no_wrap: bool,
}

impl Default for TextStyle {
    fn default() -> Self {
        Self {
            family: FontFamilyKind::Sans,
            size: 14.0,
            weight: 400,
            color: RgbaColor::WHITE,
            align: TextAlign::Left,
            valign: VAlign::Center,
            tabular_nums: false,
            tracking_em: 0.0,
            no_wrap: true,
        }
    }
}
