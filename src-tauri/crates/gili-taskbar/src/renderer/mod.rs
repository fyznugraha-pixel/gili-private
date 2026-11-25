pub mod context_menu;
pub mod pinned_apps;
pub mod start_search;
pub mod system_tray;
pub mod window_preview;

use crate::model::{
    NavbarBackground, NavbarModuleView, NavbarPosition, NavbarShape, NavbarStyle, TaskbarState,
};
use crate::modules::{is_supported_custom_module, measure_custom_module, paint_custom_module};
use crate::renderer::pinned_apps::{measure_pinned_apps, paint_pinned_apps};
use crate::renderer::start_search::{measure_start_search, paint_start_search};
use crate::renderer::system_tray::{measure_tray_module, paint_tray_module};
use gili_core::color::RgbaColor;
use gili_native_gfx::{
    compute_calibrated_glass_palette, is_hex_light_navbar, paint_anchored_notch_surface,
    paint_floating_glass_surface, CalibratedGlassPalette, GfxCanvas, NotchPosition, RectF, SizeF,
};

#[derive(Debug, Clone, PartialEq)]
pub enum TaskbarHitAction {
    Start,
    Search,
    AppClick(String),
    HiddenTray,
    ControlCenter,
    Volume,
    Notifications,
    ClockCalendar,
    ModuleClick(String),
    ModuleSubAction { module_id: String, action: String },
}

#[derive(Debug, Clone)]
pub struct TaskbarHitEntry {
    pub rect: RectF,
    pub action: TaskbarHitAction,
}

#[derive(Debug, Clone, Default)]
pub struct TaskbarHitMap {
    pub dock_rect: RectF,
    pub entries: Vec<TaskbarHitEntry>,
}

impl TaskbarHitMap {
    pub fn push(&mut self, rect: RectF, action: TaskbarHitAction) {
        self.entries.push(TaskbarHitEntry { rect, action });
    }

    pub fn hit_test(&self, x: f32, y: f32) -> Option<TaskbarHitAction> {
        for e in self.entries.iter().rev() {
            let r = e.rect;
            if x >= r.x && x <= r.right() && y >= r.y && y <= r.bottom() {
                return Some(e.action.clone());
            }
        }
        None
    }
}

#[derive(Debug, Clone, Copy)]
pub struct TaskbarPalette {
    pub is_light: bool,
    pub fg_primary: RgbaColor,
    pub fg_strong: RgbaColor,
    pub fg_tray: RgbaColor,
    pub fg_icon: RgbaColor,
    pub fg_muted: RgbaColor,
    pub start_blue: RgbaColor,
    pub separator: RgbaColor,
    pub active_bg: RgbaColor,
    pub hover_bg: RgbaColor,
}

impl TaskbarPalette {
    pub fn resolve(is_light: bool) -> Self {
        if is_light {
            // Exact tokens from `src/App.css` `.navbar-surface-light`
            Self {
                is_light: true,
                fg_primary: RgbaColor::rgb(24, 24, 27), // #18181b
                fg_strong: RgbaColor::rgb(24, 24, 27),
                fg_tray: RgbaColor::rgb(24, 24, 27),
                fg_icon: RgbaColor::rgb(24, 24, 27),
                fg_muted: RgbaColor::rgb(82, 82, 91), // #52525b
                start_blue: RgbaColor::rgb(76, 194, 255), // fill-[#4cc2ff] preserved on light surface
                separator: RgbaColor::new(0, 0, 0, 0.15),
                active_bg: RgbaColor::new(0, 0, 0, 0.06),
                hover_bg: RgbaColor::new(0, 0, 0, 0.09),
            }
        } else {
            Self {
                is_light: false,
                fg_primary: RgbaColor::WHITE,
                fg_strong: RgbaColor::WHITE.with_alpha(0.85),
                fg_tray: RgbaColor::WHITE.with_alpha(0.70),
                fg_icon: RgbaColor::WHITE.with_alpha(0.65),
                fg_muted: RgbaColor::WHITE.with_alpha(0.55),
                start_blue: RgbaColor::rgb(76, 194, 255), // #4cc2ff
                separator: RgbaColor::WHITE.with_alpha(0.10),
                active_bg: RgbaColor::WHITE.with_alpha(0.09),
                hover_bg: RgbaColor::WHITE.with_alpha(0.09),
            }
        }
    }
}

pub fn resolve_surface_palette(state: &TaskbarState) -> (CalibratedGlassPalette, bool) {
    let cfg = &state.config;
    let is_liquid = cfg.style == NavbarStyle::Liquid;
    let is_follow = cfg.style == NavbarStyle::FollowNotch
        || cfg.background == NavbarBackground::FollowNotch;
    let manual_alpha = (cfg.opacity / 100.0).clamp(0.15, 1.0);
    let eff_alpha = if is_follow { state.notch_opacity } else { manual_alpha };
    let manual_blur = if is_liquid {
        cfg.blur
    } else if manual_alpha < 0.98 {
        36.0
    } else {
        0.0
    };
    let eff_blur = if is_follow { state.notch_blur } else { manual_blur };
    let is_translucent = if is_follow {
        state.notch_is_translucent
    } else {
        is_liquid || manual_alpha < 0.98
    };
    let custom_hex = if !is_follow && cfg.background == NavbarBackground::Custom {
        Some(cfg.custom_color.as_deref().unwrap_or("#0f172a"))
    } else {
        None
    };
    let is_light = if is_follow {
        state.notch_is_light
    } else if let Some(hex) = custom_hex {
        is_hex_light_navbar(hex)
    } else {
        false
    };

    let glass = compute_calibrated_glass_palette(
        eff_alpha,
        eff_blur,
        is_light,
        false,
        custom_hex,
        is_translucent,
        !is_translucent,
    );
    (glass, is_light)
}

#[derive(Debug, Clone)]
enum BuiltSlot {
    StartSearch(SizeF),
    CoreApps(SizeF),
    TrayItem(String, SizeF),
    CustomModule(String, NavbarModuleView, SizeF),
}

impl BuiltSlot {
    fn size(&self) -> SizeF {
        match self {
            Self::StartSearch(s)
            | Self::CoreApps(s)
            | Self::TrayItem(_, s)
            | Self::CustomModule(_, _, s) => *s,
        }
    }
}

fn build_groups(canvas: &GfxCanvas<'_>, state: &TaskbarState) -> (Vec<Vec<BuiltSlot>>, f32, f32) {
    let thickness = state.config.taskbar_height.clamp(36.0, 64.0);
    let slot_size = (thickness - 8.0).max(24.0);
    let is_vertical = state.config.position.is_vertical();
    let mut rendered_apps = false;
    let mut groups: [Vec<BuiltSlot>; 3] = [Vec::new(), Vec::new(), Vec::new()];

    for m in &state.config.modules {
        if !m.enabled {
            continue;
        }
        let g_idx = (m.group.clamp(1, 3) - 1) as usize;
        match m.id.as_str() {
            "startSearch" => {
                groups[g_idx].push(BuiltSlot::StartSearch(measure_start_search(slot_size, is_vertical)));
            }
            "pinnedApps" | "runningApps" => {
                if !rendered_apps {
                    rendered_apps = true;
                    let sz = measure_pinned_apps(canvas, state, slot_size, is_vertical);
                    if sz.w > 0.0 && sz.h > 0.0 {
                        groups[g_idx].push(BuiltSlot::CoreApps(sz));
                    }
                }
            }
            "hiddenTray" | "systemIcons" | "notifications" | "clockDate" => {
                let sz = measure_tray_module(canvas, &m.id, slot_size, is_vertical, state);
                if sz.w > 0.0 && sz.h > 0.0 {
                    groups[g_idx].push(BuiltSlot::TrayItem(m.id.clone(), sz));
                }
            }
            other => {
                if is_supported_custom_module(other) {
                    let sz = measure_custom_module(canvas, other, m.view, slot_size, is_vertical, state);
                    if sz.w > 0.0 && sz.h > 0.0 {
                        groups[g_idx].push(BuiltSlot::CustomModule(m.id.clone(), m.view, sz));
                    }
                }
            }
        }
    }

    let non_empty: Vec<Vec<BuiltSlot>> = groups.into_iter().filter(|g| !g.is_empty()).collect();
    (non_empty, thickness, slot_size)
}

fn measure_group_axis(group: &[BuiltSlot], is_vertical: bool) -> f32 {
    let mut total = 0.0_f32;
    for (i, item) in group.iter().enumerate() {
        if i > 0 {
            total += 4.0; // gap-1 inside each group
        }
        let sz = item.size();
        total += if is_vertical { sz.h } else { sz.w };
    }
    total
}

/// Paints the full Taskbar Dock (floating or anchored with concave ears, horizontal or vertical)
/// aligned to the configured edge of `(canvas_w, canvas_h)` and returns the live hit map.
pub fn paint_taskbar_dock(
    canvas: &mut GfxCanvas<'_>,
    canvas_w: f32,
    canvas_h: f32,
    state: &TaskbarState,
    draw_shadow: bool,
) -> TaskbarHitMap {
    let cfg = &state.config;
    let is_anchored = cfg.shape == NavbarShape::Anchored;
    let pos = cfg.position;
    let is_vertical = pos.is_vertical();
    let (groups, thickness, slot_size) = build_groups(canvas, state);

    let pad_axis = if is_anchored { 10.0 } else { 14.0 };
    let spacing_gap = cfg.icon_spacing.gap_px();
    let sep_span = 13.0_f32; // mx-1.5 (6) + 1px + mx-1.5 (6)

    let mut content_axis = 0.0_f32;
    for (g_idx, grp) in groups.iter().enumerate() {
        if g_idx > 0 {
            content_axis += spacing_gap + sep_span + spacing_gap;
        }
        content_axis += measure_group_axis(grp, is_vertical);
    }

    let (dock_w, dock_h) = if is_vertical {
        (thickness, content_axis + pad_axis * 2.0)
    } else {
        (content_axis + pad_axis * 2.0, thickness)
    };

    let edge_gap = if is_anchored { 0.0 } else { cfg.distance_from_edge };
    let dock_rect = match pos {
        NavbarPosition::Bottom => RectF::new(
            ((canvas_w - dock_w) * 0.5).round(),
            (canvas_h - edge_gap - dock_h).round(),
            dock_w.round(),
            dock_h.round(),
        ),
        NavbarPosition::Top => RectF::new(
            ((canvas_w - dock_w) * 0.5).round(),
            edge_gap.round(),
            dock_w.round(),
            dock_h.round(),
        ),
        NavbarPosition::Left => RectF::new(
            edge_gap.round(),
            ((canvas_h - dock_h) * 0.5).round(),
            dock_w.round(),
            dock_h.round(),
        ),
        NavbarPosition::Right => RectF::new(
            (canvas_w - edge_gap - dock_w).round(),
            ((canvas_h - dock_h) * 0.5).round(),
            dock_w.round(),
            dock_h.round(),
        ),
    };

    let (glass, is_light) = resolve_surface_palette(state);
    let pal = TaskbarPalette::resolve(is_light);

    // 1. Paint dock surface (Anchored concave ears vs Floating frosted glass / solid rounded rect)
    if is_anchored {
        let ear_radius = (thickness * 0.58 + (cfg.corner_radius - 10.0) * 0.4)
            .round()
            .clamp(28.0, 40.0);
        let notch_pos = match pos {
            NavbarPosition::Bottom => NotchPosition::Bottom,
            NavbarPosition::Top => NotchPosition::Top,
            NavbarPosition::Left => NotchPosition::Left,
            NavbarPosition::Right => NotchPosition::Right,
        };
        paint_anchored_notch_surface(canvas, dock_rect, ear_radius, cfg.corner_radius, notch_pos, &glass);
    } else {
        paint_floating_glass_surface(
            canvas,
            dock_rect,
            cfg.corner_radius,
            &glass,
            pos != NavbarPosition::Top,
            draw_shadow,
        );
    }

    // 2. Paint groups + separators inside dock_rect
    let mut hits = TaskbarHitMap {
        dock_rect,
        entries: Vec::new(),
    };
    let sep_len = (slot_size - 6.0).min(20.0);
    let mut cursor = (if is_vertical { dock_rect.y } else { dock_rect.x }) + pad_axis;

    for (g_idx, grp) in groups.iter().enumerate() {
        if g_idx > 0 {
            cursor += spacing_gap;
            let sep_rect = if is_vertical {
                RectF::new(dock_rect.center_x() - sep_len * 0.5, cursor + 6.0, sep_len, 1.0)
            } else {
                RectF::new(cursor + 6.0, dock_rect.center_y() - sep_len * 0.5, 1.0, sep_len)
            };
            canvas.fill_rect(sep_rect, pal.separator);
            cursor += sep_span + spacing_gap;
        }

        for (item_idx, item) in grp.iter().enumerate() {
            if item_idx > 0 {
                cursor += 4.0;
            }
            let sz = item.size();
            let item_rect = if is_vertical {
                RectF::new(dock_rect.center_x() - sz.w * 0.5, cursor, sz.w, sz.h)
            } else {
                RectF::new(cursor, dock_rect.center_y() - sz.h * 0.5, sz.w, sz.h)
            };
            match item {
                BuiltSlot::StartSearch(_) => {
                    paint_start_search(canvas, item_rect, slot_size, pos, state, &pal, &mut hits);
                }
                BuiltSlot::CoreApps(_) => {
                    paint_pinned_apps(canvas, item_rect, slot_size, pos, state, &pal, &mut hits);
                }
                BuiltSlot::TrayItem(id, _) => {
                    paint_tray_module(canvas, id, item_rect, pos, state, &pal, &mut hits);
                }
                BuiltSlot::CustomModule(id, view, _) => {
                    paint_custom_module(canvas, id, *view, item_rect, slot_size, pos, state, &pal, &mut hits);
                }
            }
            cursor += if is_vertical { sz.h } else { sz.w };
        }
    }

    hits
}
