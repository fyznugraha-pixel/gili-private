use windows::core::Result;
use windows::Foundation::Numerics::Matrix3x2;
use windows::Win32::Foundation::HWND;
use windows::Win32::Graphics::Direct2D::Common::D2D1_COLOR_F;
use windows::Win32::Graphics::Direct2D::{ID2D1DeviceContext, ID2D1Factory1};
use windows::Win32::Graphics::DirectWrite::IDWriteFactory;
use windows::Win32::Graphics::Dxgi::Common::DXGI_FORMAT_UNKNOWN;
use windows::Win32::Graphics::Dxgi::{DXGI_PRESENT, DXGI_SWAP_CHAIN_FLAG};

use super::backdrop::{BackdropStyle, CompositionVisualTree};
use super::device::{bind_swap_chain_target, D2dDeviceBundle};
use super::image_cache::BitmapCache;

/// Direct2D + DXGI Flip-Sequential Composition surface bound to a Win32 HWND.
pub struct D2dCompositionSurface {
    device: D2dDeviceBundle,
    pub(super) d2d_ctx: ID2D1DeviceContext,
    visual_tree: CompositionVisualTree,
    pub(super) bitmap_cache: BitmapCache,
    width_px: u32,
    height_px: u32,
    dpi: f32,
    backdrop_style: BackdropStyle,
}

impl D2dCompositionSurface {
    pub fn new(hwnd: HWND, width_px: u32, height_px: u32, dpi: f32) -> Result<Self> {
        let w = width_px.max(1);
        let h = height_px.max(1);
        let safe_dpi = if dpi > 0.0 { dpi } else { 96.0 };
        let device = D2dDeviceBundle::create(hwnd, w, h, safe_dpi)?;
        let visual_tree =
            CompositionVisualTree::attach(&device.compositor, &device.target, &device.comp_surface)?;
        let d2d_ctx = device.d2d_ctx.clone();
        let scale = safe_dpi / 96.0;
        visual_tree.update(BackdropStyle::Solid, w as f32 / scale, h as f32 / scale, 0.0, true);

        Ok(Self {
            device,
            d2d_ctx,
            visual_tree,
            bitmap_cache: BitmapCache::new(24),
            width_px: w,
            height_px: h,
            dpi: safe_dpi,
            backdrop_style: BackdropStyle::Solid,
        })
    }

    pub fn resize(&mut self, width_px: u32, height_px: u32, dpi: f32) -> Result<()> {
        let w = width_px.max(1);
        let h = height_px.max(1);
        let safe_dpi = if dpi > 0.0 { dpi } else { 96.0 };
        if self.width_px == w && self.height_px == h && (self.dpi - safe_dpi).abs() < 0.01 {
            return Ok(());
        }

        if self.width_px != w || self.height_px != h {
            unsafe {
                self.d2d_ctx.SetTarget(None);
                self.device.swap_chain.ResizeBuffers(
                    0,
                    w,
                    h,
                    DXGI_FORMAT_UNKNOWN,
                    DXGI_SWAP_CHAIN_FLAG(0),
                )?;
            }
            self.width_px = w;
            self.height_px = h;
        }
        self.dpi = safe_dpi;
        bind_swap_chain_target(&self.d2d_ctx, &self.device.swap_chain, safe_dpi)
    }

    pub fn begin_draw(&self) {
        unsafe {
            self.d2d_ctx.BeginDraw();
            self.d2d_ctx.SetTransform(&Matrix3x2::identity());
            self.d2d_ctx.Clear(Some(&D2D1_COLOR_F::default()));
        }
    }

    pub fn end_draw(&self) -> Result<()> {
        unsafe {
            self.d2d_ctx.EndDraw(None, None)?;
            let hr = self.device.swap_chain.Present(1, DXGI_PRESENT(0));
            if hr.0 != 0x087A0001u32 as i32 {
                hr.ok()?;
            }
        }
        Ok(())
    }

    pub fn factory(&self) -> &ID2D1Factory1 {
        &self.device.d2d_factory
    }

    pub fn dwrite(&self) -> &IDWriteFactory {
        &self.device.dwrite_factory
    }

    pub fn dpi(&self) -> f32 {
        self.dpi
    }

    pub fn size_dip(&self) -> (f32, f32) {
        let scale = self.dpi / 96.0;
        (self.width_px as f32 / scale, self.height_px as f32 / scale)
    }

    pub fn set_backdrop_style(&mut self, style: BackdropStyle, radius_dip: f32, visible: bool) {
        self.backdrop_style = style;
        let (w_dip, h_dip) = self.size_dip();
        self.visual_tree
            .update(style, w_dip, h_dip, radius_dip, visible);
    }

    pub fn clear_image_cache(&mut self) {
        self.bitmap_cache.clear();
    }
}
