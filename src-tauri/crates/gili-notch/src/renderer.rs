use crate::hud::{paint_auto_layout_notif_card, paint_uniform_hud_pill};
use crate::idle::{
    measure_idle_layout_width, paint_compact_pill, paint_idle_bar, paint_media_idle_pill,
};
use crate::model::{
    NotchHitMap, NotchRenderOutput, NotchShape, NotchState, NotchVariant,
};
use crate::panel_frame::paint_panel_frame;
use crate::surface::{is_bottom_position, paint_notch_surface};
use crate::tabs::paint_expanded_tab;
use gili_native_gfx::canvas::GfxCanvas;
use gili_native_gfx::geometry::RectF;
use gili_native_gfx::notch_geometry::NotchPosition;

pub fn is_expanded_variant(variant: NotchVariant) -> bool {
    matches!(variant, NotchVariant::Expanded | NotchVariant::NotifCard)
}

/// Computes the exact logical body rectangle of the Notch/Island inside a viewport.
pub fn compute_body_rect(
    viewport_w: f32,
    viewport_h: f32,
    body_w: f32,
    body_h: f32,
    state: &NotchState,
) -> RectF {
    let offset = if state.surface.shape == NotchShape::Island {
        state.surface.island_top_offset
    } else {
        0.0
    };
    let is_bot = is_bottom_position(state.surface.position);

    let x = match state.surface.position {
        NotchPosition::Left | NotchPosition::TopLeft | NotchPosition::BottomLeft => offset,
        NotchPosition::Right | NotchPosition::TopRight | NotchPosition::BottomRight => {
            (viewport_w - body_w - offset).max(0.0)
        }
        _ => ((viewport_w - body_w) * 0.5).round(),
    };
    let y = match state.surface.position {
        NotchPosition::Left | NotchPosition::Right => ((viewport_h - body_h) * 0.5).round(),
        _ if is_bot => (viewport_h - body_h - offset).max(0.0),
        _ => offset,
    };

    RectF::new(x, y, body_w, body_h)
}

/// Computes the target body size `(w, h)` for the active variant matching `App.tsx::variants`.
pub fn compute_variant_size(canvas: &GfxCanvas<'_>, state: &NotchState) -> (f32, f32) {
    let idle_h = state.idle.size.height();
    let h_scale = idle_h / 32.0;
    match state.variant {
        NotchVariant::Hidden => (0.0, 0.0),
        NotchVariant::Compact => ((52.0 * h_scale).round(), (7.0 * h_scale).round()),
        NotchVariant::Idle => (measure_idle_layout_width(canvas, &state.idle), idle_h),
        NotchVariant::Media => (264.0, (48.0 * h_scale).round()),
        NotchVariant::PomoIdle => (280.0, (40.0 * h_scale).round()),
        NotchVariant::NotifHud => (250.0, (48.0 * h_scale).round()),
        NotchVariant::NotifCompact => (280.0, (48.0 * h_scale).round()),
        NotchVariant::NotifCard => (380.0, 82.0),
        NotchVariant::Expanded => {
            let h = if is_bottom_position(state.surface.position) { 330.0 } else { 292.0 };
            (680.0, h)
        }
    }
}

/// Paints the Notch/Island surface and active variant content inside an explicit `body_rect`.
pub fn paint_notch(
    canvas: &mut GfxCanvas<'_>,
    body_rect: RectF,
    state: &NotchState,
) -> NotchRenderOutput {
    let mut hit_map = NotchHitMap::default();
    if state.variant == NotchVariant::Hidden || body_rect.w <= 0.0 || body_rect.h <= 0.0 {
        return NotchRenderOutput::default();
    }

    let is_expanded = is_expanded_variant(state.variant);
    let radii = paint_notch_surface(canvas, body_rect, &state.surface, is_expanded);

    enum BodyClipKind {
        Layer,
        Rect,
        None,
    }

    // Inner content container clips to the exact rounded notch/island body geometry
    let clip_r = radii.corner_radius;
    let body_clip = if state.surface.shape == NotchShape::Island && clip_r > 0.0 {
        if canvas.push_clip_rounded_rect(body_rect, clip_r) {
            BodyClipKind::Layer
        } else {
            BodyClipKind::None
        }
    } else {
        let clip_params = gili_native_gfx::notch_geometry::NotchPathParams {
            width: body_rect.w,
            height: body_rect.h,
            ear_radius: 0.0,
            bottom_radius: radii.corner_radius,
            is_island: false,
            position: state.surface.position,
            dpr: 1.0,
        };
        if let Some(geo) = gili_native_gfx::notch_geometry::build_notch_fill_geometry(
            canvas.d2d_factory(),
            body_rect.x,
            body_rect.y,
            clip_params,
        ) {
            canvas.push_clip_geometry(body_rect, &geo);
            BodyClipKind::Layer
        } else {
            canvas.push_clip_rect(body_rect);
            BodyClipKind::Rect
        }
    };

    let mut content_rect = None;
    match state.variant {
        NotchVariant::Hidden => {}
        NotchVariant::Compact => {
            paint_compact_pill(canvas, body_rect, state.surface.is_light, &mut hit_map);
        }
        NotchVariant::Idle => {
            paint_idle_bar(canvas, body_rect, &state.idle, state.surface.is_light, &mut hit_map);
        }
        NotchVariant::Media => {
            paint_media_idle_pill(
                canvas,
                body_rect,
                &state.media,
                state.idle.size,
                state.idle.font_size,
                state.surface.is_light,
                state.idle.custom_text_color,
                &mut hit_map,
            );
        }
        NotchVariant::PomoIdle => {
            paint_idle_bar(canvas, body_rect, &state.idle, state.surface.is_light, &mut hit_map);
        }
        NotchVariant::NotifHud => {
            paint_uniform_hud_pill(canvas, body_rect, &state.notif, state.surface.is_light, &mut hit_map);
        }
        NotchVariant::NotifCard | NotchVariant::NotifCompact => {
            paint_auto_layout_notif_card(canvas, body_rect, &state.notif, &mut hit_map);
        }
        NotchVariant::Expanded => {
            let inner = paint_panel_frame(
                canvas,
                body_rect,
                &state.frame,
                state.surface.theme_mode,
                state.surface.is_light,
                &mut hit_map,
            );
            paint_expanded_tab(
                canvas,
                inner,
                state.frame.active_tab,
                &state.tabs,
                state.surface.is_light,
                &mut hit_map,
            );
            content_rect = Some(inner);
        }
    }

    match body_clip {
        BodyClipKind::Layer => canvas.pop_layer(),
        BodyClipKind::Rect => canvas.pop_clip(),
        BodyClipKind::None => {}
    }

    NotchRenderOutput {
        body_rect,
        content_rect,
        hit_map,
    }
}
