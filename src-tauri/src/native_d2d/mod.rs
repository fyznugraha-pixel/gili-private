pub mod accent;
pub mod backdrop;
pub mod device;
pub mod draw_ops;
pub mod icon_paths;
pub mod icons;
pub mod image_cache;
pub mod monitor;
pub mod primitives;
pub mod surface;
pub mod text;
pub mod window;

pub use accent::extract_dominant_accent_from_rgba;
pub use backdrop::BackdropStyle;
pub use icon_paths::{tab_lucide_icon, LucideIcon};
pub use image_cache::BitmapCache;
pub use monitor::{enumerate_monitors, resolve_monitor_by_id, MonitorRectInfo};
pub use primitives::{RectF, Rgba};
pub use surface::D2dCompositionSurface;
pub use text::{TextAlign, TextStyle};
pub use window::{
    create_composited_overlay_window, init_sta_and_dispatcher_queue, move_resize_topmost,
    set_click_through, WM_APP_SYNC,
};
