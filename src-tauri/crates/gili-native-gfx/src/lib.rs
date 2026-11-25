pub mod canvas;
pub mod device;
pub mod frosted_glass;
pub mod geometry;
pub mod notch_geometry;
pub mod snapshot;
pub mod spring;
pub mod surface;

pub use canvas::{GfxCanvas, GradientStop, TextMetrics};
pub use device::GfxDevice;
pub use frosted_glass::{
    compute_calibrated_glass_palette, is_hex_light_navbar, paint_anchored_notch_surface,
    paint_floating_glass_surface, paint_gaussian_drop_shadow, CalibratedGlassPalette,
};
pub use geometry::{FontFamilyKind, PointF, RectF, SizeF, TextAlign, TextStyle, VAlign};
pub use notch_geometry::{
    build_notch_fill_geometry, build_notch_outline_geometry, get_notch_surface_metrics,
    NotchPathParams, NotchPosition, NotchSurfaceMetrics,
};
pub use snapshot::render_to_png;
pub use spring::{cubic_bezier_ease, SpringParams, SpringValue};
pub use surface::DCompSurface;
