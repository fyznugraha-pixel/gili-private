use crate::model::SettingsSectionId;
use gili_core::color::RgbaColor;
use gili_native_gfx::canvas::GfxCanvas;
use gili_native_gfx::geometry::{PointF, RectF};

fn pt(r: RectF, nx: f32, ny: f32) -> PointF {
    let s = r.w.min(r.h);
    let ox = r.x + (r.w - s) * 0.5;
    let oy = r.y + (r.h - s) * 0.5;
    PointF::new(ox + s * (nx / 24.0), oy + s * (ny / 24.0))
}

fn sub_rect(r: RectF, x0: f32, y0: f32, w: f32, h: f32) -> RectF {
    let s = r.w.min(r.h);
    let ox = r.x + (r.w - s) * 0.5;
    let oy = r.y + (r.h - s) * 0.5;
    RectF::new(
        ox + s * (x0 / 24.0),
        oy + s * (y0 / 24.0),
        s * (w / 24.0),
        s * (h / 24.0),
    )
}

fn scale_sw(r: RectF, sw_24: f32) -> f32 {
    let s = r.w.min(r.h);
    (sw_24 * (s / 24.0)).max(1.0)
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum UiIcon {
    Globe,
    Zap,
    Smile,
    User,
    AppWindow,
    Timer,
    MapPin,
    ChevronRight,
    ChevronDown,
    Monitor,
    MoveVertical,
    Moon,
    Layers,
    Droplets,
    Blend,
    Scaling,
    Layout,
    Type,
    Palette,
    Activity,
    Clock,
    Volume2,
    BellOff,
    Send,
    ClipboardList,
    ScanText,
    Keyboard,
    PlusCircle,
    StickyNote,
    Music,
    Play,
    EyeOff,
    PictureInPicture,
    MessageCircle,
    LayoutDashboard,
    RefreshCw,
    Trash2,
    AlertTriangle,
    Eye,
    SlidersHorizontal,
    GripVertical,
    ChevronUp,
    ArrowLeftRight,
    RotateCcw,
    Sparkles,
    Lock,
    Battery,
    Cpu,
    MemoryStick,
    Wifi,
    Gauge,
    CloudSun,
    ListTodo,
    Bell,
    FolderDown,
    Ban,
    Plus,
    X,
    ZoomIn,
    Tag,
    Shield,
    Maximize2,
    Search,
    CheckCircle2,
    ArrowUp,
    ArrowDown,
    ExternalLink,
    Sliders,
    Heart,
    Copy,
    QrCode,
    Leaf,
    Power,
    Gamepad2,
    BatteryCharging,
    Grid2x2,
    Square,
}

pub fn draw_panel_left_icon(canvas: &mut GfxCanvas<'_>, r: RectF, color: RgbaColor, open: bool) {
    let sw = scale_sw(r, 2.0);
    canvas.stroke_rounded_rect(sub_rect(r, 3.0, 3.0, 18.0, 18.0), r.w * (2.0 / 24.0), color, sw);
    canvas.draw_line(pt(r, 9.0, 3.0), pt(r, 9.0, 21.0), color, sw, true);
    let chevron = if open {
        [pt(r, 14.0, 9.0), pt(r, 17.0, 12.0), pt(r, 14.0, 15.0)]
    } else {
        [pt(r, 16.0, 9.0), pt(r, 13.0, 12.0), pt(r, 16.0, 15.0)]
    };
    canvas.draw_polyline(&chevron, color, sw, true, false);
}

pub fn draw_minus_icon(canvas: &mut GfxCanvas<'_>, r: RectF, color: RgbaColor) {
    let sw = scale_sw(r, 2.0);
    canvas.draw_line(pt(r, 5.0, 12.0), pt(r, 19.0, 12.0), color, sw, true);
}

pub fn draw_maximize_icon(canvas: &mut GfxCanvas<'_>, r: RectF, color: RgbaColor, restore: bool) {
    let sw = scale_sw(r, 2.0);
    if restore {
        canvas.draw_polyline(&[pt(r, 4.0, 14.0), pt(r, 10.0, 14.0), pt(r, 10.0, 20.0)], color, sw, true, false);
        canvas.draw_line(pt(r, 3.0, 21.0), pt(r, 10.0, 14.0), color, sw, true);
        canvas.draw_polyline(&[pt(r, 20.0, 10.0), pt(r, 14.0, 10.0), pt(r, 14.0, 4.0)], color, sw, true, false);
        canvas.draw_line(pt(r, 21.0, 3.0), pt(r, 14.0, 10.0), color, sw, true);
    } else {
        canvas.draw_polyline(&[pt(r, 15.0, 3.0), pt(r, 21.0, 3.0), pt(r, 21.0, 9.0)], color, sw, true, false);
        canvas.draw_polyline(&[pt(r, 9.0, 21.0), pt(r, 3.0, 21.0), pt(r, 3.0, 15.0)], color, sw, true, false);
        canvas.draw_line(pt(r, 21.0, 3.0), pt(r, 14.0, 10.0), color, sw, true);
        canvas.draw_line(pt(r, 3.0, 21.0), pt(r, 10.0, 14.0), color, sw, true);
    }
}

pub fn draw_close_icon(canvas: &mut GfxCanvas<'_>, r: RectF, color: RgbaColor) {
    let sw = scale_sw(r, 2.0);
    canvas.draw_line(pt(r, 6.0, 6.0), pt(r, 18.0, 18.0), color, sw, true);
    canvas.draw_line(pt(r, 18.0, 6.0), pt(r, 6.0, 18.0), color, sw, true);
}

pub fn draw_search_icon(canvas: &mut GfxCanvas<'_>, r: RectF, color: RgbaColor) {
    let sw = scale_sw(r, 2.0);
    let rad = r.w.min(r.h) * (8.0 / 24.0);
    canvas.stroke_circle(pt(r, 11.0, 11.0), rad, color, sw);
    canvas.draw_line(pt(r, 16.65, 16.65), pt(r, 21.0, 21.0), color, sw, true);
}

pub fn draw_check_icon(canvas: &mut GfxCanvas<'_>, r: RectF, color: RgbaColor) {
    let sw = scale_sw(r, 2.2);
    canvas.draw_polyline(&[pt(r, 5.0, 12.5), pt(r, 10.0, 17.5), pt(r, 19.5, 7.0)], color, sw, true, false);
}

pub fn draw_section_icon(
    canvas: &mut GfxCanvas<'_>,
    section: SettingsSectionId,
    r: RectF,
    color: RgbaColor,
) {
    let sw = scale_sw(r, 2.2);
    let rad_sm = r.w.min(r.h) * (1.5 / 24.0);
    match section {
        SettingsSectionId::About => {
            canvas.stroke_circle(pt(r, 12.0, 12.0), r.w.min(r.h) * (10.0 / 24.0), color, sw);
            canvas.draw_line(pt(r, 12.0, 16.0), pt(r, 12.0, 12.0), color, sw, true);
            canvas.fill_circle(pt(r, 12.0, 8.0), scale_sw(r, 1.15), color);
        }
        SettingsSectionId::Support => {
            let pts = [
                pt(r, 12.0, 20.5), pt(r, 5.2, 13.7), pt(r, 2.8, 10.6), pt(r, 3.0, 6.8),
                pt(r, 5.5, 4.3), pt(r, 8.8, 4.1), pt(r, 12.0, 7.0), pt(r, 15.2, 4.1),
                pt(r, 18.5, 4.3), pt(r, 21.0, 6.8), pt(r, 21.2, 10.6), pt(r, 18.8, 13.7),
            ];
            canvas.draw_polyline(&pts, color, sw, true, true);
        }
        SettingsSectionId::Tabs => {
            canvas.stroke_rounded_rect(sub_rect(r, 3.0, 3.0, 7.0, 7.0), rad_sm, color, sw);
            canvas.stroke_rounded_rect(sub_rect(r, 14.0, 3.0, 7.0, 7.0), rad_sm, color, sw);
            canvas.stroke_rounded_rect(sub_rect(r, 14.0, 14.0, 7.0, 7.0), rad_sm, color, sw);
            canvas.stroke_rounded_rect(sub_rect(r, 3.0, 14.0, 7.0, 7.0), rad_sm, color, sw);
        }
        SettingsSectionId::Appearance => draw_ui_icon(canvas, UiIcon::Palette, r, color, 2.2),
        SettingsSectionId::Idle => {
            canvas.stroke_rounded_rect(sub_rect(r, 3.0, 3.0, 18.0, 18.0), rad_sm, color, sw);
            canvas.draw_line(pt(r, 9.0, 3.0), pt(r, 9.0, 21.0), color, sw, true);
            canvas.draw_line(pt(r, 15.0, 3.0), pt(r, 15.0, 21.0), color, sw, true);
        }
        SettingsSectionId::Standby => draw_ui_icon(canvas, UiIcon::Clock, r, color, 2.2),
        SettingsSectionId::Navbar => {
            canvas.stroke_rounded_rect(sub_rect(r, 3.0, 3.0, 18.0, 18.0), rad_sm, color, sw);
            canvas.draw_line(pt(r, 3.0, 15.0), pt(r, 21.0, 15.0), color, sw, true);
        }
        SettingsSectionId::Widgets => draw_ui_icon(canvas, UiIcon::LayoutDashboard, r, color, 2.2),
        SettingsSectionId::General => {
            canvas.draw_line(pt(r, 4.0, 21.0), pt(r, 4.0, 14.0), color, sw, true);
            canvas.draw_line(pt(r, 4.0, 10.0), pt(r, 4.0, 3.0), color, sw, true);
            canvas.draw_line(pt(r, 1.0, 14.0), pt(r, 7.0, 14.0), color, sw, true);
            canvas.draw_line(pt(r, 12.0, 21.0), pt(r, 12.0, 12.0), color, sw, true);
            canvas.draw_line(pt(r, 12.0, 8.0), pt(r, 12.0, 3.0), color, sw, true);
            canvas.draw_line(pt(r, 9.0, 8.0), pt(r, 15.0, 8.0), color, sw, true);
            canvas.draw_line(pt(r, 20.0, 21.0), pt(r, 20.0, 16.0), color, sw, true);
            canvas.draw_line(pt(r, 20.0, 12.0), pt(r, 20.0, 3.0), color, sw, true);
            canvas.draw_line(pt(r, 17.0, 16.0), pt(r, 23.0, 16.0), color, sw, true);
        }
        SettingsSectionId::Notifications => {
            canvas.draw_polyline(
                &[
                    pt(r, 6.0, 8.0), pt(r, 8.0, 4.0), pt(r, 12.0, 2.5), pt(r, 16.0, 4.0),
                    pt(r, 18.0, 8.0), pt(r, 19.0, 14.5), pt(r, 21.0, 17.0), pt(r, 3.0, 17.0), pt(r, 5.0, 14.5),
                ],
                color,
                sw,
                true,
                true,
            );
            canvas.draw_line(pt(r, 10.3, 21.0), pt(r, 13.7, 21.0), color, sw, true);
        }
        SettingsSectionId::Shortcuts => draw_ui_icon(canvas, UiIcon::Keyboard, r, color, 2.2),
        SettingsSectionId::System => {
            canvas.draw_polyline(
                &[
                    pt(r, 12.0, 22.0), pt(r, 17.5, 19.0), pt(r, 20.0, 13.0), pt(r, 20.0, 6.0),
                    pt(r, 12.0, 3.0), pt(r, 4.0, 6.0), pt(r, 4.0, 13.0), pt(r, 6.5, 19.0),
                ],
                color,
                sw,
                true,
                true,
            );
            canvas.draw_polyline(&[pt(r, 9.0, 12.0), pt(r, 11.0, 14.0), pt(r, 15.0, 10.0)], color, sw, true, false);
        }
    }
}

pub fn draw_ui_icon(
    canvas: &mut GfxCanvas<'_>,
    icon: UiIcon,
    r: RectF,
    color: RgbaColor,
    sw_24: f32,
) {
    let sw = scale_sw(r, sw_24);
    let s = r.w.min(r.h);
    let rad_sm = s * (1.8 / 24.0);
    match icon {
        UiIcon::Globe => {
            let rad = s * (10.0 / 24.0);
            canvas.stroke_circle(pt(r, 12.0, 12.0), rad, color, sw);
            canvas.draw_line(pt(r, 2.0, 12.0), pt(r, 22.0, 12.0), color, sw, true);
            canvas.draw_polyline(&[pt(r, 12.0, 2.0), pt(r, 8.2, 8.0), pt(r, 8.2, 16.0), pt(r, 12.0, 22.0)], color, sw, true, false);
            canvas.draw_polyline(&[pt(r, 12.0, 2.0), pt(r, 15.8, 8.0), pt(r, 15.8, 16.0), pt(r, 12.0, 22.0)], color, sw, true, false);
        }
        UiIcon::Zap => {
            canvas.draw_polyline(
                &[pt(r, 13.0, 2.0), pt(r, 3.0, 14.0), pt(r, 12.0, 14.0), pt(r, 11.0, 22.0), pt(r, 21.0, 10.0), pt(r, 12.0, 10.0)],
                color, sw, true, true,
            );
        }
        UiIcon::Smile => {
            canvas.stroke_circle(pt(r, 12.0, 12.0), s * (10.0 / 24.0), color, sw);
            canvas.draw_polyline(&[pt(r, 8.0, 14.5), pt(r, 10.0, 16.5), pt(r, 14.0, 16.5), pt(r, 16.0, 14.5)], color, sw, true, false);
            canvas.fill_circle(pt(r, 9.0, 9.0), scale_sw(r, 1.1), color);
            canvas.fill_circle(pt(r, 15.0, 9.0), scale_sw(r, 1.1), color);
        }
        UiIcon::User => {
            canvas.stroke_circle(pt(r, 12.0, 7.5), s * (4.0 / 24.0), color, sw);
            canvas.draw_polyline(&[pt(r, 5.0, 21.0), pt(r, 6.5, 16.5), pt(r, 17.5, 16.5), pt(r, 19.0, 21.0)], color, sw, true, false);
        }
        UiIcon::AppWindow => {
            canvas.stroke_rounded_rect(sub_rect(r, 2.0, 4.0, 20.0, 16.0), rad_sm, color, sw);
            canvas.draw_line(pt(r, 2.0, 9.0), pt(r, 22.0, 9.0), color, sw, true);
            canvas.draw_line(pt(r, 10.0, 4.0), pt(r, 10.0, 9.0), color, sw, true);
            canvas.draw_line(pt(r, 6.0, 4.0), pt(r, 6.0, 9.0), color, sw, true);
        }
        UiIcon::Timer => {
            canvas.draw_line(pt(r, 10.0, 2.0), pt(r, 14.0, 2.0), color, sw, true);
            canvas.draw_line(pt(r, 12.0, 14.0), pt(r, 15.0, 11.0), color, sw, true);
            canvas.stroke_circle(pt(r, 12.0, 14.0), s * (8.0 / 24.0), color, sw);
        }
        UiIcon::MapPin => {
            canvas.draw_polyline(
                &[pt(r, 12.0, 22.0), pt(r, 6.0, 14.5), pt(r, 5.0, 10.0), pt(r, 7.0, 5.5), pt(r, 12.0, 3.0), pt(r, 17.0, 5.5), pt(r, 19.0, 10.0), pt(r, 18.0, 14.5)],
                color, sw, true, true,
            );
            canvas.stroke_circle(pt(r, 12.0, 10.0), s * (2.8 / 24.0), color, sw);
        }
        UiIcon::ChevronRight => {
            canvas.draw_polyline(&[pt(r, 9.0, 6.0), pt(r, 15.0, 12.0), pt(r, 9.0, 18.0)], color, sw, true, false);
        }
        UiIcon::ChevronDown => {
            canvas.draw_polyline(&[pt(r, 6.0, 9.0), pt(r, 12.0, 15.0), pt(r, 18.0, 9.0)], color, sw, true, false);
        }
        UiIcon::Monitor => {
            canvas.stroke_rounded_rect(sub_rect(r, 2.0, 3.0, 20.0, 14.0), rad_sm, color, sw);
            canvas.draw_line(pt(r, 8.0, 21.0), pt(r, 16.0, 21.0), color, sw, true);
            canvas.draw_line(pt(r, 12.0, 17.0), pt(r, 12.0, 21.0), color, sw, true);
        }
        UiIcon::MoveVertical => {
            canvas.draw_line(pt(r, 12.0, 2.0), pt(r, 12.0, 22.0), color, sw, true);
            canvas.draw_polyline(&[pt(r, 8.0, 6.0), pt(r, 12.0, 2.0), pt(r, 16.0, 6.0)], color, sw, true, false);
            canvas.draw_polyline(&[pt(r, 8.0, 18.0), pt(r, 12.0, 22.0), pt(r, 16.0, 18.0)], color, sw, true, false);
        }
        UiIcon::Moon => {
            canvas.draw_arc(pt(r, 12.0, 12.0), s * (8.5 / 24.0), 10.0, 240.0, color, sw, true);
            canvas.draw_arc(pt(r, 15.0, 9.0), s * (6.2 / 24.0), 40.0, 180.0, color, sw, true);
        }
        UiIcon::Layers => {
            canvas.draw_polyline(&[pt(r, 12.0, 3.0), pt(r, 3.0, 7.5), pt(r, 12.0, 12.0), pt(r, 21.0, 7.5)], color, sw, true, true);
            canvas.draw_polyline(&[pt(r, 3.0, 12.0), pt(r, 12.0, 16.5), pt(r, 21.0, 12.0)], color, sw, true, false);
            canvas.draw_polyline(&[pt(r, 3.0, 16.5), pt(r, 12.0, 21.0), pt(r, 21.0, 16.5)], color, sw, true, false);
        }
        UiIcon::Droplets => {
            canvas.draw_polyline(&[pt(r, 12.0, 3.0), pt(r, 7.0, 13.0), pt(r, 9.0, 19.0), pt(r, 12.0, 21.0), pt(r, 15.0, 19.0), pt(r, 17.0, 13.0)], color, sw, true, true);
        }
        UiIcon::Blend => {
            canvas.stroke_circle(pt(r, 9.5, 9.5), s * (6.0 / 24.0), color, sw);
            canvas.stroke_circle(pt(r, 14.5, 14.5), s * (6.0 / 24.0), color, sw);
        }
        UiIcon::Scaling => {
            canvas.stroke_rounded_rect(sub_rect(r, 3.0, 3.0, 18.0, 18.0), rad_sm, color, sw);
            canvas.stroke_rounded_rect(sub_rect(r, 3.0, 13.0, 8.0, 8.0), rad_sm * 0.5, color, sw);
            canvas.draw_polyline(&[pt(r, 16.0, 3.0), pt(r, 21.0, 3.0), pt(r, 21.0, 8.0)], color, sw, true, false);
            canvas.draw_line(pt(r, 13.0, 11.0), pt(r, 21.0, 3.0), color, sw, true);
        }
        UiIcon::Layout => {
            canvas.stroke_rounded_rect(sub_rect(r, 3.0, 3.0, 18.0, 18.0), rad_sm, color, sw);
            canvas.draw_line(pt(r, 3.0, 9.0), pt(r, 21.0, 9.0), color, sw, true);
            canvas.draw_line(pt(r, 9.0, 21.0), pt(r, 9.0, 9.0), color, sw, true);
        }
        UiIcon::Type => {
            canvas.draw_polyline(&[pt(r, 4.0, 7.0), pt(r, 4.0, 4.0), pt(r, 20.0, 4.0), pt(r, 20.0, 7.0)], color, sw, true, false);
            canvas.draw_line(pt(r, 9.0, 20.0), pt(r, 15.0, 20.0), color, sw, true);
            canvas.draw_line(pt(r, 12.0, 4.0), pt(r, 12.0, 20.0), color, sw, true);
        }
        UiIcon::Palette => {
            canvas.stroke_circle(pt(r, 12.0, 12.0), s * (9.5 / 24.0), color, sw);
            for p in [pt(r, 8.5, 10.0), pt(r, 13.0, 7.5), pt(r, 16.5, 10.5), pt(r, 15.5, 15.5)] {
                canvas.fill_circle(p, scale_sw(r, 1.35), color);
            }
        }
        UiIcon::Activity => {
            canvas.draw_polyline(&[pt(r, 2.0, 12.0), pt(r, 6.0, 12.0), pt(r, 9.0, 3.0), pt(r, 15.0, 21.0), pt(r, 18.0, 12.0), pt(r, 22.0, 12.0)], color, sw, true, false);
        }
        UiIcon::Clock => {
            canvas.stroke_circle(pt(r, 12.0, 12.0), s * (10.0 / 24.0), color, sw);
            canvas.draw_polyline(&[pt(r, 12.0, 6.0), pt(r, 12.0, 12.0), pt(r, 16.0, 14.0)], color, sw, true, false);
        }
        UiIcon::Volume2 => {
            canvas.draw_polyline(&[pt(r, 11.0, 5.0), pt(r, 6.0, 9.0), pt(r, 2.0, 9.0), pt(r, 2.0, 15.0), pt(r, 6.0, 15.0), pt(r, 11.0, 19.0)], color, sw, true, true);
            canvas.draw_arc(pt(r, 14.0, 12.0), s * (3.5 / 24.0), -45.0, 90.0, color, sw, true);
            canvas.draw_arc(pt(r, 14.0, 12.0), s * (6.5 / 24.0), -50.0, 100.0, color, sw, true);
        }
        UiIcon::BellOff => {
            canvas.draw_polyline(&[pt(r, 7.0, 8.0), pt(r, 12.0, 3.0), pt(r, 17.0, 8.0), pt(r, 18.0, 15.0), pt(r, 4.0, 15.0), pt(r, 6.0, 12.0)], color, sw, true, false);
            canvas.draw_line(pt(r, 10.5, 20.0), pt(r, 13.5, 20.0), color, sw, true);
            canvas.draw_line(pt(r, 3.0, 3.0), pt(r, 21.0, 21.0), color, sw, true);
        }
        UiIcon::Send => {
            canvas.draw_polyline(&[pt(r, 22.0, 2.0), pt(r, 11.0, 13.0)], color, sw, true, false);
            canvas.draw_polyline(&[pt(r, 22.0, 2.0), pt(r, 15.0, 22.0), pt(r, 11.0, 13.0), pt(r, 2.0, 9.0)], color, sw, true, true);
        }
        UiIcon::ClipboardList => {
            canvas.stroke_rounded_rect(sub_rect(r, 8.0, 2.0, 8.0, 4.0), rad_sm * 0.5, color, sw);
            canvas.stroke_rounded_rect(sub_rect(r, 4.0, 4.0, 16.0, 18.0), rad_sm, color, sw);
            canvas.draw_line(pt(r, 9.0, 11.0), pt(r, 16.0, 11.0), color, sw, true);
            canvas.draw_line(pt(r, 9.0, 15.5), pt(r, 16.0, 15.5), color, sw, true);
        }
        UiIcon::ScanText => {
            canvas.draw_polyline(&[pt(r, 3.0, 7.0), pt(r, 3.0, 3.0), pt(r, 7.0, 3.0)], color, sw, true, false);
            canvas.draw_polyline(&[pt(r, 17.0, 3.0), pt(r, 21.0, 3.0), pt(r, 21.0, 7.0)], color, sw, true, false);
            canvas.draw_polyline(&[pt(r, 21.0, 17.0), pt(r, 21.0, 21.0), pt(r, 17.0, 21.0)], color, sw, true, false);
            canvas.draw_polyline(&[pt(r, 7.0, 21.0), pt(r, 3.0, 21.0), pt(r, 3.0, 17.0)], color, sw, true, false);
            canvas.draw_line(pt(r, 7.0, 9.0), pt(r, 17.0, 9.0), color, sw, true);
            canvas.draw_line(pt(r, 7.0, 12.5), pt(r, 15.0, 12.5), color, sw, true);
            canvas.draw_line(pt(r, 7.0, 16.0), pt(r, 13.0, 16.0), color, sw, true);
        }
        UiIcon::Keyboard => {
            canvas.stroke_rounded_rect(sub_rect(r, 2.0, 4.0, 20.0, 16.0), rad_sm, color, sw);
            canvas.draw_line(pt(r, 7.0, 16.0), pt(r, 17.0, 16.0), color, sw, true);
            for (x, y) in [(6.5, 8.5), (10.5, 8.5), (14.5, 8.5), (17.5, 8.5), (6.5, 12.0), (12.0, 12.0), (17.5, 12.0)] {
                canvas.fill_circle(pt(r, x, y), scale_sw(r, 0.9), color);
            }
        }
        UiIcon::PlusCircle => {
            canvas.stroke_circle(pt(r, 12.0, 12.0), s * (10.0 / 24.0), color, sw);
            canvas.draw_line(pt(r, 8.0, 12.0), pt(r, 16.0, 12.0), color, sw, true);
            canvas.draw_line(pt(r, 12.0, 8.0), pt(r, 12.0, 16.0), color, sw, true);
        }
        UiIcon::StickyNote => {
            canvas.stroke_rounded_rect(sub_rect(r, 3.0, 3.0, 18.0, 18.0), rad_sm, color, sw);
            canvas.draw_polyline(&[pt(r, 15.0, 21.0), pt(r, 15.0, 15.0), pt(r, 21.0, 15.0)], color, sw, true, false);
        }
        UiIcon::Music => {
            canvas.draw_polyline(&[pt(r, 9.0, 18.0), pt(r, 9.0, 5.0), pt(r, 21.0, 3.0), pt(r, 21.0, 16.0)], color, sw, true, false);
            canvas.stroke_circle(pt(r, 6.0, 18.0), s * (3.0 / 24.0), color, sw);
            canvas.stroke_circle(pt(r, 18.0, 16.0), s * (3.0 / 24.0), color, sw);
        }
        UiIcon::Play => {
            canvas.draw_polyline(&[pt(r, 6.0, 3.0), pt(r, 20.0, 12.0), pt(r, 6.0, 21.0)], color, sw, true, true);
        }
        UiIcon::EyeOff => {
            canvas.draw_polyline(&[pt(r, 3.0, 12.0), pt(r, 8.0, 6.0), pt(r, 16.0, 6.0), pt(r, 21.0, 12.0), pt(r, 16.0, 18.0), pt(r, 8.0, 18.0)], color, sw, true, true);
            canvas.draw_line(pt(r, 3.0, 3.0), pt(r, 21.0, 21.0), color, sw, true);
        }
        UiIcon::PictureInPicture => {
            canvas.stroke_rounded_rect(sub_rect(r, 2.0, 4.0, 20.0, 16.0), rad_sm, color, sw);
            canvas.stroke_rounded_rect(sub_rect(r, 11.0, 12.0, 8.0, 6.0), rad_sm * 0.5, color, sw);
        }
        UiIcon::MessageCircle => {
            canvas.draw_polyline(
                &[pt(r, 7.9, 20.0), pt(r, 3.0, 21.0), pt(r, 4.0, 16.1), pt(r, 4.0, 9.0), pt(r, 8.0, 4.0), pt(r, 16.0, 4.0), pt(r, 20.0, 9.0), pt(r, 20.0, 15.0), pt(r, 15.0, 20.0)],
                color, sw, true, true,
            );
        }
        UiIcon::LayoutDashboard => {
            canvas.stroke_rounded_rect(sub_rect(r, 3.0, 3.0, 7.0, 9.0), rad_sm * 0.8, color, sw);
            canvas.stroke_rounded_rect(sub_rect(r, 14.0, 3.0, 7.0, 5.0), rad_sm * 0.8, color, sw);
            canvas.stroke_rounded_rect(sub_rect(r, 14.0, 12.0, 7.0, 9.0), rad_sm * 0.8, color, sw);
            canvas.stroke_rounded_rect(sub_rect(r, 3.0, 16.0, 7.0, 5.0), rad_sm * 0.8, color, sw);
        }
        UiIcon::RefreshCw => {
            canvas.draw_arc(pt(r, 12.0, 12.0), s * (8.5 / 24.0), 40.0, 270.0, color, sw, true);
            canvas.draw_polyline(&[pt(r, 16.0, 3.0), pt(r, 21.0, 3.0), pt(r, 21.0, 8.0)], color, sw, true, false);
        }
        UiIcon::Trash2 => {
            canvas.draw_line(pt(r, 3.0, 6.0), pt(r, 21.0, 6.0), color, sw, true);
            canvas.draw_polyline(&[pt(r, 19.0, 6.0), pt(r, 18.0, 20.0), pt(r, 6.0, 20.0), pt(r, 5.0, 6.0)], color, sw, true, false);
            canvas.draw_polyline(&[pt(r, 8.0, 6.0), pt(r, 9.0, 3.0), pt(r, 15.0, 3.0), pt(r, 16.0, 6.0)], color, sw, true, false);
            canvas.draw_line(pt(r, 10.0, 11.0), pt(r, 10.0, 17.0), color, sw, true);
            canvas.draw_line(pt(r, 14.0, 11.0), pt(r, 14.0, 17.0), color, sw, true);
        }
        UiIcon::AlertTriangle => {
            canvas.draw_polyline(&[pt(r, 12.0, 3.0), pt(r, 2.5, 20.0), pt(r, 21.5, 20.0)], color, sw, true, true);
            canvas.draw_line(pt(r, 12.0, 9.0), pt(r, 12.0, 14.0), color, sw, true);
            canvas.fill_circle(pt(r, 12.0, 17.2), scale_sw(r, 1.0), color);
        }
        UiIcon::Eye => {
            canvas.draw_polyline(
                &[pt(r, 2.0, 12.0), pt(r, 6.5, 6.5), pt(r, 12.0, 5.0), pt(r, 17.5, 6.5), pt(r, 22.0, 12.0), pt(r, 17.5, 17.5), pt(r, 12.0, 19.0), pt(r, 6.5, 17.5)],
                color, sw, true, true,
            );
            canvas.stroke_circle(pt(r, 12.0, 12.0), s * (3.0 / 24.0), color, sw);
        }
        UiIcon::SlidersHorizontal => {
            canvas.draw_line(pt(r, 21.0, 4.0), pt(r, 14.0, 4.0), color, sw, true);
            canvas.draw_line(pt(r, 10.0, 4.0), pt(r, 3.0, 4.0), color, sw, true);
            canvas.draw_line(pt(r, 14.0, 2.0), pt(r, 14.0, 6.0), color, sw, true);
            canvas.draw_line(pt(r, 21.0, 12.0), pt(r, 12.0, 12.0), color, sw, true);
            canvas.draw_line(pt(r, 8.0, 12.0), pt(r, 3.0, 12.0), color, sw, true);
            canvas.draw_line(pt(r, 8.0, 10.0), pt(r, 8.0, 14.0), color, sw, true);
            canvas.draw_line(pt(r, 21.0, 20.0), pt(r, 16.0, 20.0), color, sw, true);
            canvas.draw_line(pt(r, 12.0, 20.0), pt(r, 3.0, 20.0), color, sw, true);
            canvas.draw_line(pt(r, 16.0, 18.0), pt(r, 16.0, 22.0), color, sw, true);
        }
        UiIcon::GripVertical => {
            let dr = scale_sw(r, 1.15);
            for gx in [9.0, 15.0] {
                for gy in [5.5, 12.0, 18.5] {
                    canvas.fill_circle(pt(r, gx, gy), dr, color);
                }
            }
        }
        UiIcon::ChevronUp => {
            canvas.draw_polyline(&[pt(r, 6.0, 15.0), pt(r, 12.0, 9.0), pt(r, 18.0, 15.0)], color, sw, true, false);
        }
        UiIcon::ArrowLeftRight => {
            canvas.draw_polyline(&[pt(r, 17.0, 3.0), pt(r, 21.0, 7.0), pt(r, 17.0, 11.0)], color, sw, true, false);
            canvas.draw_line(pt(r, 21.0, 7.0), pt(r, 3.0, 7.0), color, sw, true);
            canvas.draw_polyline(&[pt(r, 7.0, 21.0), pt(r, 3.0, 17.0), pt(r, 7.0, 13.0)], color, sw, true, false);
            canvas.draw_line(pt(r, 3.0, 17.0), pt(r, 21.0, 17.0), color, sw, true);
        }
        UiIcon::RotateCcw => {
            canvas.draw_arc(pt(r, 12.0, 12.0), s * (8.5 / 24.0), -140.0, 270.0, color, sw, true);
            canvas.draw_polyline(&[pt(r, 3.0, 3.0), pt(r, 3.0, 9.0), pt(r, 9.0, 9.0)], color, sw, true, false);
        }
        UiIcon::Sparkles => {
            canvas.draw_polyline(
                &[pt(r, 12.0, 3.0), pt(r, 14.0, 9.5), pt(r, 20.5, 11.5), pt(r, 14.0, 13.5), pt(r, 12.0, 20.0), pt(r, 10.0, 13.5), pt(r, 3.5, 11.5), pt(r, 10.0, 9.5)],
                color, sw, true, true,
            );
            canvas.draw_line(pt(r, 19.0, 3.0), pt(r, 19.0, 7.0), color, sw, true);
            canvas.draw_line(pt(r, 17.0, 5.0), pt(r, 21.0, 5.0), color, sw, true);
        }
        UiIcon::Lock => {
            canvas.stroke_rounded_rect(sub_rect(r, 4.0, 11.0, 16.0, 10.0), rad_sm, color, sw);
            canvas.draw_arc(pt(r, 12.0, 11.0), s * (4.5 / 24.0), 180.0, 180.0, color, sw, true);
        }
        UiIcon::Battery => {
            canvas.stroke_rounded_rect(sub_rect(r, 2.0, 7.0, 17.0, 10.0), rad_sm, color, sw);
            canvas.draw_line(pt(r, 22.0, 10.5), pt(r, 22.0, 13.5), color, sw, true);
            canvas.fill_rounded_rect(sub_rect(r, 5.0, 10.0, 9.0, 4.0), rad_sm * 0.4, color);
        }
        UiIcon::Cpu => {
            canvas.stroke_rounded_rect(sub_rect(r, 5.0, 5.0, 14.0, 14.0), rad_sm, color, sw);
            canvas.stroke_rounded_rect(sub_rect(r, 9.0, 9.0, 6.0, 6.0), rad_sm * 0.4, color, sw);
            for v in [9.0, 15.0] {
                canvas.draw_line(pt(r, v, 2.0), pt(r, v, 5.0), color, sw, true);
                canvas.draw_line(pt(r, v, 19.0), pt(r, v, 22.0), color, sw, true);
                canvas.draw_line(pt(r, 2.0, v), pt(r, 5.0, v), color, sw, true);
                canvas.draw_line(pt(r, 19.0, v), pt(r, 22.0, v), color, sw, true);
            }
        }
        UiIcon::MemoryStick => {
            canvas.stroke_rounded_rect(sub_rect(r, 3.0, 7.0, 18.0, 9.0), rad_sm, color, sw);
            for lx in [7.0, 11.0, 15.0] {
                canvas.draw_line(pt(r, lx, 16.0), pt(r, lx, 19.5), color, sw, true);
            }
        }
        UiIcon::Wifi => {
            canvas.draw_arc(pt(r, 12.0, 19.0), s * (11.0 / 24.0), -135.0, 90.0, color, sw, true);
            canvas.draw_arc(pt(r, 12.0, 19.0), s * (7.0 / 24.0), -135.0, 90.0, color, sw, true);
            canvas.fill_circle(pt(r, 12.0, 19.0), scale_sw(r, 1.3), color);
        }
        UiIcon::Gauge => {
            canvas.draw_arc(pt(r, 12.0, 14.0), s * (9.0 / 24.0), -200.0, 220.0, color, sw, true);
            canvas.draw_line(pt(r, 12.0, 14.0), pt(r, 16.5, 9.5), color, sw, true);
        }
        UiIcon::CloudSun => {
            canvas.draw_arc(pt(r, 15.0, 8.0), s * (4.0 / 24.0), -160.0, 220.0, color, sw, true);
            canvas.draw_polyline(
                &[pt(r, 7.0, 19.0), pt(r, 17.0, 19.0), pt(r, 19.5, 16.0), pt(r, 17.0, 12.5), pt(r, 12.0, 11.0), pt(r, 7.5, 13.0), pt(r, 5.0, 16.0)],
                color, sw, true, true,
            );
        }
        UiIcon::ListTodo => {
            canvas.stroke_rounded_rect(sub_rect(r, 3.0, 5.0, 6.0, 6.0), rad_sm * 0.6, color, sw);
            canvas.draw_line(pt(r, 13.0, 8.0), pt(r, 21.0, 8.0), color, sw, true);
            canvas.stroke_rounded_rect(sub_rect(r, 3.0, 14.0, 6.0, 6.0), rad_sm * 0.6, color, sw);
            canvas.draw_line(pt(r, 13.0, 17.0), pt(r, 21.0, 17.0), color, sw, true);
        }
        UiIcon::Bell => {
            canvas.draw_polyline(
                &[pt(r, 6.0, 9.0), pt(r, 8.0, 4.5), pt(r, 12.0, 3.0), pt(r, 16.0, 4.5), pt(r, 18.0, 9.0), pt(r, 19.0, 15.0), pt(r, 21.0, 17.0), pt(r, 3.0, 17.0), pt(r, 5.0, 15.0)],
                color, sw, true, true,
            );
            canvas.draw_line(pt(r, 10.3, 21.0), pt(r, 13.7, 21.0), color, sw, true);
        }
        UiIcon::FolderDown => {
            canvas.draw_polyline(
                &[pt(r, 3.0, 6.0), pt(r, 9.5, 6.0), pt(r, 11.5, 8.5), pt(r, 21.0, 8.5), pt(r, 21.0, 19.0), pt(r, 3.0, 19.0)],
                color, sw, true, true,
            );
            canvas.draw_line(pt(r, 12.0, 11.0), pt(r, 12.0, 16.0), color, sw, true);
            canvas.draw_polyline(&[pt(r, 9.5, 14.0), pt(r, 12.0, 16.5), pt(r, 14.5, 14.0)], color, sw, true, false);
        }
        UiIcon::Ban => {
            canvas.stroke_circle(pt(r, 12.0, 12.0), s * (9.5 / 24.0), color, sw);
            canvas.draw_line(pt(r, 5.5, 5.5), pt(r, 18.5, 18.5), color, sw, true);
        }
        UiIcon::Plus => {
            canvas.draw_line(pt(r, 12.0, 5.0), pt(r, 12.0, 19.0), color, sw, true);
            canvas.draw_line(pt(r, 5.0, 12.0), pt(r, 19.0, 12.0), color, sw, true);
        }
        UiIcon::X => draw_close_icon(canvas, r, color),
        UiIcon::ZoomIn => {
            canvas.stroke_circle(pt(r, 11.0, 11.0), s * (7.5 / 24.0), color, sw);
            canvas.draw_line(pt(r, 16.5, 16.5), pt(r, 21.0, 21.0), color, sw, true);
            canvas.draw_line(pt(r, 11.0, 8.0), pt(r, 11.0, 14.0), color, sw, true);
            canvas.draw_line(pt(r, 8.0, 11.0), pt(r, 14.0, 11.0), color, sw, true);
        }
        UiIcon::Tag => {
            canvas.draw_polyline(
                &[pt(r, 12.0, 3.0), pt(r, 21.0, 12.0), pt(r, 13.0, 20.0), pt(r, 4.0, 11.0), pt(r, 4.0, 3.0)],
                color, sw, true, true,
            );
            canvas.fill_circle(pt(r, 8.0, 7.5), scale_sw(r, 1.15), color);
        }
        UiIcon::Shield => {
            canvas.draw_polyline(
                &[pt(r, 12.0, 21.5), pt(r, 17.5, 18.5), pt(r, 20.0, 12.5), pt(r, 20.0, 5.5), pt(r, 12.0, 2.5), pt(r, 4.0, 5.5), pt(r, 4.0, 12.5), pt(r, 6.5, 18.5)],
                color, sw, true, true,
            );
        }
        UiIcon::Maximize2 => draw_maximize_icon(canvas, r, color, false),
        UiIcon::Search => draw_search_icon(canvas, r, color),
        UiIcon::CheckCircle2 => {
            canvas.stroke_circle(pt(r, 12.0, 12.0), s * (9.5 / 24.0), color, sw);
            canvas.draw_polyline(&[pt(r, 8.0, 12.5), pt(r, 11.0, 15.5), pt(r, 16.5, 9.5)], color, sw, true, false);
        }
        UiIcon::ArrowUp => {
            canvas.draw_line(pt(r, 12.0, 19.0), pt(r, 12.0, 5.0), color, sw, true);
            canvas.draw_polyline(&[pt(r, 5.0, 12.0), pt(r, 12.0, 5.0), pt(r, 19.0, 12.0)], color, sw, true, false);
        }
        UiIcon::ArrowDown => {
            canvas.draw_line(pt(r, 12.0, 5.0), pt(r, 12.0, 19.0), color, sw, true);
            canvas.draw_polyline(&[pt(r, 5.0, 12.0), pt(r, 12.0, 19.0), pt(r, 19.0, 12.0)], color, sw, true, false);
        }
        UiIcon::ExternalLink => {
            canvas.draw_polyline(&[pt(r, 15.0, 3.0), pt(r, 21.0, 3.0), pt(r, 21.0, 9.0)], color, sw, true, false);
            canvas.draw_line(pt(r, 10.0, 14.0), pt(r, 21.0, 3.0), color, sw, true);
            canvas.draw_polyline(&[pt(r, 18.0, 13.0), pt(r, 18.0, 19.0), pt(r, 5.0, 19.0), pt(r, 5.0, 6.0), pt(r, 11.0, 6.0)], color, sw, true, false);
        }
        UiIcon::Sliders => {
            canvas.draw_line(pt(r, 4.0, 21.0), pt(r, 4.0, 14.0), color, sw, true);
            canvas.draw_line(pt(r, 4.0, 10.0), pt(r, 4.0, 3.0), color, sw, true);
            canvas.draw_line(pt(r, 12.0, 21.0), pt(r, 12.0, 12.0), color, sw, true);
            canvas.draw_line(pt(r, 12.0, 8.0), pt(r, 12.0, 3.0), color, sw, true);
            canvas.draw_line(pt(r, 20.0, 21.0), pt(r, 20.0, 16.0), color, sw, true);
            canvas.draw_line(pt(r, 20.0, 12.0), pt(r, 20.0, 3.0), color, sw, true);
            canvas.draw_line(pt(r, 2.0, 14.0), pt(r, 6.0, 14.0), color, sw, true);
            canvas.draw_line(pt(r, 10.0, 8.0), pt(r, 14.0, 8.0), color, sw, true);
            canvas.draw_line(pt(r, 18.0, 16.0), pt(r, 22.0, 16.0), color, sw, true);
        }
        UiIcon::Heart => {
            canvas.draw_polyline(
                &[
                    pt(r, 12.0, 20.5), pt(r, 5.2, 13.7), pt(r, 2.8, 10.6), pt(r, 3.0, 6.8),
                    pt(r, 5.5, 4.3), pt(r, 8.8, 4.1), pt(r, 12.0, 7.0), pt(r, 15.2, 4.1),
                    pt(r, 18.5, 4.3), pt(r, 21.0, 6.8), pt(r, 21.2, 10.6), pt(r, 18.8, 13.7),
                ],
                color, sw, true, true,
            );
        }
        UiIcon::Copy => {
            canvas.stroke_rounded_rect(sub_rect(r, 9.0, 9.0, 11.0, 11.0), rad_sm, color, sw);
            canvas.draw_polyline(&[pt(r, 6.0, 15.0), pt(r, 4.5, 15.0), pt(r, 4.5, 4.5), pt(r, 15.0, 4.5), pt(r, 15.0, 6.0)], color, sw, true, false);
        }
        UiIcon::QrCode => {
            canvas.stroke_rounded_rect(sub_rect(r, 3.0, 3.0, 7.0, 7.0), rad_sm * 0.5, color, sw);
            canvas.stroke_rounded_rect(sub_rect(r, 14.0, 3.0, 7.0, 7.0), rad_sm * 0.5, color, sw);
            canvas.stroke_rounded_rect(sub_rect(r, 3.0, 14.0, 7.0, 7.0), rad_sm * 0.5, color, sw);
            canvas.fill_rounded_rect(sub_rect(r, 14.0, 14.0, 3.0, 3.0), 0.5, color);
            canvas.fill_rounded_rect(sub_rect(r, 18.5, 18.5, 2.5, 2.5), 0.5, color);
        }
        UiIcon::Leaf => {
            canvas.draw_polyline(&[pt(r, 5.0, 19.0), pt(r, 7.0, 9.0), pt(r, 14.0, 4.0), pt(r, 20.0, 4.0), pt(r, 19.0, 11.0), pt(r, 13.0, 18.0)], color, sw, true, true);
            canvas.draw_line(pt(r, 4.0, 20.0), pt(r, 13.5, 10.5), color, sw, true);
        }
        UiIcon::Power => {
            canvas.draw_arc(pt(r, 12.0, 13.0), s * (7.5 / 24.0), -50.0, 280.0, color, sw, true);
            canvas.draw_line(pt(r, 12.0, 3.0), pt(r, 12.0, 11.5), color, sw, true);
        }
        UiIcon::Gamepad2 => {
            canvas.stroke_rounded_rect(sub_rect(r, 2.5, 7.0, 19.0, 10.0), rad_sm * 2.0, color, sw);
            canvas.draw_line(pt(r, 7.5, 10.0), pt(r, 7.5, 14.0), color, sw, true);
            canvas.draw_line(pt(r, 5.5, 12.0), pt(r, 9.5, 12.0), color, sw, true);
            canvas.fill_circle(pt(r, 15.5, 10.5), scale_sw(r, 1.0), color);
            canvas.fill_circle(pt(r, 17.5, 13.0), scale_sw(r, 1.0), color);
        }
        UiIcon::BatteryCharging => {
            canvas.stroke_rounded_rect(sub_rect(r, 2.0, 7.0, 17.0, 10.0), rad_sm, color, sw);
            canvas.draw_line(pt(r, 22.0, 10.5), pt(r, 22.0, 13.5), color, sw, true);
            canvas.draw_polyline(&[pt(r, 11.0, 8.5), pt(r, 8.5, 12.0), pt(r, 11.5, 12.0), pt(r, 9.5, 15.5)], color, sw, true, false);
        }
        UiIcon::Grid2x2 => {
            canvas.stroke_rounded_rect(sub_rect(r, 3.0, 3.0, 18.0, 18.0), rad_sm, color, sw);
            canvas.draw_line(pt(r, 12.0, 3.0), pt(r, 12.0, 21.0), color, sw, true);
            canvas.draw_line(pt(r, 3.0, 12.0), pt(r, 21.0, 12.0), color, sw, true);
        }
        UiIcon::Square => {
            canvas.fill_rounded_rect(sub_rect(r, 5.0, 5.0, 14.0, 14.0), rad_sm, color);
        }
    }
}
