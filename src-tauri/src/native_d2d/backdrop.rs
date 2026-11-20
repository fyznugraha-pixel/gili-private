use std::sync::Mutex;
use windows::core::{implement, Interface, Result, GUID, HSTRING, PCWSTR};
use windows::Foundation::Numerics::Vector2;
use windows::Foundation::{IPropertyValue, PropertyValue};
use windows::Graphics::Effects::{
    IGraphicsEffect, IGraphicsEffectSource, IGraphicsEffectSource_Impl, IGraphicsEffect_Impl,
};
use windows::UI::Composition::Desktop::DesktopWindowTarget;
use windows::UI::Composition::{
    CompositionBackdropBrush, CompositionBrush, CompositionEffectBrush,
    CompositionEffectSourceParameter, CompositionRoundedRectangleGeometry, Compositor,
    ContainerVisual, ICompositionSurface, SpriteVisual,
};
use windows::Win32::Foundation::E_INVALIDARG;
use windows::Win32::Graphics::Direct2D::Common::D2D1_BORDER_MODE_HARD;
use windows::Win32::Graphics::Direct2D::{
    CLSID_D2D1GaussianBlur, D2D1_GAUSSIANBLUR_OPTIMIZATION_BALANCED,
    D2D1_GAUSSIANBLUR_PROP_BORDER_MODE, D2D1_GAUSSIANBLUR_PROP_OPTIMIZATION,
    D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION,
};
use windows::Win32::System::WinRT::Graphics::Direct2D::{
    IGraphicsEffectD2D1Interop, IGraphicsEffectD2D1Interop_Impl, GRAPHICS_EFFECT_PROPERTY_MAPPING,
    GRAPHICS_EFFECT_PROPERTY_MAPPING_DIRECT,
};

#[derive(Clone, Copy, Debug, PartialEq, Eq, Default)]
pub enum BackdropStyle {
    #[default]
    Solid,
    Glass,
    Clear,
}

#[implement(IGraphicsEffect, IGraphicsEffectSource, IGraphicsEffectD2D1Interop)]
struct GaussianBlurEffect {
    name: Mutex<HSTRING>,
    source: IGraphicsEffectSource,
    blur_amount: f32,
}

impl GaussianBlurEffect {
    fn new(source: IGraphicsEffectSource, blur_amount: f32) -> Self {
        Self { name: Mutex::new(HSTRING::from("GiliD2dBlur")), source, blur_amount }
    }
}

impl IGraphicsEffectSource_Impl for GaussianBlurEffect_Impl {}

impl IGraphicsEffect_Impl for GaussianBlurEffect_Impl {
    fn Name(&self) -> Result<HSTRING> {
        Ok(self.name.lock().map(|g| g.clone()).unwrap_or_default())
    }
    fn SetName(&self, name: &HSTRING) -> Result<()> {
        if let Ok(mut g) = self.name.lock() {
            *g = name.clone();
        }
        Ok(())
    }
}

impl IGraphicsEffectD2D1Interop_Impl for GaussianBlurEffect_Impl {
    fn GetEffectId(&self) -> Result<GUID> {
        Ok(CLSID_D2D1GaussianBlur)
    }
    fn GetNamedPropertyMapping(
        &self,
        name: &PCWSTR,
        index: *mut u32,
        mapping: *mut GRAPHICS_EFFECT_PROPERTY_MAPPING,
    ) -> Result<()> {
        let prop = String::from_utf16_lossy(unsafe { name.as_wide() });
        let idx = match prop.as_str() {
            "BlurAmount" => D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION.0 as u32,
            "Optimization" => D2D1_GAUSSIANBLUR_PROP_OPTIMIZATION.0 as u32,
            "BorderMode" => D2D1_GAUSSIANBLUR_PROP_BORDER_MODE.0 as u32,
            _ => return Err(E_INVALIDARG.into()),
        };
        unsafe {
            if !index.is_null() { *index = idx; }
            if !mapping.is_null() { *mapping = GRAPHICS_EFFECT_PROPERTY_MAPPING_DIRECT; }
        }
        Ok(())
    }
    fn GetPropertyCount(&self) -> Result<u32> { Ok(3) }
    fn GetProperty(&self, index: u32) -> Result<IPropertyValue> {
        let val = match index {
            0 => PropertyValue::CreateSingle(self.blur_amount)?,
            1 => PropertyValue::CreateUInt32(D2D1_GAUSSIANBLUR_OPTIMIZATION_BALANCED.0 as u32)?,
            2 => PropertyValue::CreateUInt32(D2D1_BORDER_MODE_HARD.0 as u32)?,
            _ => return Err(E_INVALIDARG.into()),
        };
        val.cast()
    }
    fn GetSource(&self, index: u32) -> Result<IGraphicsEffectSource> {
        if index == 0 { Ok(self.source.clone()) } else { Err(E_INVALIDARG.into()) }
    }
    fn GetSourceCount(&self) -> Result<u32> { Ok(1) }
}

pub(super) struct CompositionVisualTree {
    root: ContainerVisual,
    backdrop_visual: SpriteVisual,
    fg_visual: SpriteVisual,
    clip_geom: CompositionRoundedRectangleGeometry,
    blur_brush: CompositionEffectBrush,
    clear_brush: CompositionBackdropBrush,
}

impl CompositionVisualTree {
    pub fn attach(
        compositor: &Compositor,
        target: &DesktopWindowTarget,
        comp_surface: &ICompositionSurface,
    ) -> Result<Self> {
        let root = compositor.CreateContainerVisual()?;
        target.SetRoot(&root)?;

        let host_backdrop = compositor.CreateHostBackdropBrush()?;
        let source_param = CompositionEffectSourceParameter::Create(&HSTRING::from("backdrop"))?;
        let blur_effect: IGraphicsEffect = GaussianBlurEffect::new(source_param.cast()?, 14.0).into();
        let blur_brush = compositor.CreateEffectFactory(&blur_effect)?.CreateBrush()?;
        blur_brush.SetSourceParameter(&HSTRING::from("backdrop"), &host_backdrop)?;

        let clip_geom = compositor.CreateRoundedRectangleGeometry()?;
        let clip = compositor.CreateGeometricClipWithGeometry(&clip_geom)?;
        let backdrop_visual = compositor.CreateSpriteVisual()?;
        backdrop_visual.SetBrush(&blur_brush)?;
        backdrop_visual.SetClip(&clip)?;
        backdrop_visual.SetIsVisible(false)?;

        let fg_brush = compositor.CreateSurfaceBrushWithSurface(comp_surface)?;
        let fg_visual = compositor.CreateSpriteVisual()?;
        fg_visual.SetBrush(&fg_brush)?;

        let children = root.Children()?;
        children.InsertAtBottom(&backdrop_visual)?;
        children.InsertAtTop(&fg_visual)?;

        Ok(Self {
            root,
            backdrop_visual,
            fg_visual,
            clip_geom,
            blur_brush,
            clear_brush: host_backdrop,
        })
    }

    pub fn update(&self, style: BackdropStyle, w_dip: f32, h_dip: f32, r_dip: f32, visible: bool) {
        let size = Vector2 { X: w_dip.max(1.0), Y: h_dip.max(1.0) };
        let _ = self.root.SetSize(size);
        let _ = self.fg_visual.SetSize(size);
        let _ = self.root.SetIsVisible(visible);

        if !visible || style == BackdropStyle::Solid || w_dip <= 2.0 || h_dip <= 2.0 {
            let _ = self.backdrop_visual.SetIsVisible(false);
            return;
        }
        let brush: CompositionBrush = match style {
            BackdropStyle::Glass => self.blur_brush.cast().unwrap_or_else(|_| self.clear_brush.cast().unwrap()),
            BackdropStyle::Clear => self.clear_brush.cast().unwrap(),
            BackdropStyle::Solid => unreachable!(),
        };
        let _ = self.backdrop_visual.SetBrush(&brush);
        let _ = self.backdrop_visual.SetSize(size);

        let inset = if r_dip > 2.0 && w_dip > 8.0 && h_dip > 8.0 { 0.5 } else { 0.0 };
        let clip_w = (w_dip - inset * 2.0).max(1.0);
        let clip_h = (h_dip - inset * 2.0).max(1.0);
        let r = r_dip.clamp(0.0, (clip_w * 0.5).min(clip_h * 0.5));
        let _ = self.clip_geom.SetOffset(Vector2 { X: inset, Y: inset });
        let _ = self.clip_geom.SetSize(Vector2 { X: clip_w, Y: clip_h });
        let _ = self.clip_geom.SetCornerRadius(Vector2 { X: r, Y: r });
        let _ = self.backdrop_visual.SetIsVisible(true);
    }
}
