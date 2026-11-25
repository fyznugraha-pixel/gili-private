use crate::canvas::GfxCanvas;
use crate::device::GfxDevice;
use windows::core::HRESULT;
use windows::Foundation::Numerics::Matrix3x2;
use windows::Win32::Foundation::HWND;
use windows::Win32::Graphics::Direct2D::Common::{
    D2D1_ALPHA_MODE_PREMULTIPLIED, D2D1_PIXEL_FORMAT,
};
use windows::Win32::Graphics::Direct2D::{
    ID2D1Bitmap1, D2D1_BITMAP_OPTIONS_CANNOT_DRAW, D2D1_BITMAP_OPTIONS_TARGET,
    D2D1_BITMAP_PROPERTIES1, D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE,
};
use windows::Win32::Graphics::DirectComposition::{IDCompositionTarget, IDCompositionVisual};
use windows::Win32::Graphics::Dxgi::Common::{
    DXGI_ALPHA_MODE_PREMULTIPLIED, DXGI_FORMAT_B8G8R8A8_UNORM, DXGI_SAMPLE_DESC,
};
use windows::Win32::Graphics::Dxgi::{
    IDXGISurface, IDXGISwapChain1, DXGI_ERROR_DEVICE_REMOVED, DXGI_ERROR_DEVICE_RESET,
    DXGI_PRESENT, DXGI_PRESENT_PARAMETERS, DXGI_SCALING_STRETCH, DXGI_SWAP_CHAIN_DESC1,
    DXGI_SWAP_CHAIN_FLAG, DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL, DXGI_USAGE_RENDER_TARGET_OUTPUT,
};

const D2DERR_RECREATE_TARGET_HR: HRESULT = HRESULT(0x8899_000Cu32 as i32);

/// Reusable DirectComposition + DXGI Flip-Sequential swap chain surface for live native windows.
pub struct DCompSurface {
    pub hwnd: HWND,
    pub width_px: u32,
    pub height_px: u32,
    pub dpi: f32,
    pub swap_chain: IDXGISwapChain1,
    pub dcomp_target: IDCompositionTarget,
    pub dcomp_visual: IDCompositionVisual,
    pub target_bitmap: Option<ID2D1Bitmap1>,
}

impl DCompSurface {
    pub fn create(
        dev: &GfxDevice,
        hwnd: HWND,
        width_px: u32,
        height_px: u32,
        dpi: f32,
    ) -> Result<Self, String> {
        let dcomp = dev
            .dcomp_device
            .as_ref()
            .ok_or_else(|| "DirectComposition device unavailable".to_string())?;
        let w = width_px.max(1);
        let h = height_px.max(1);

        unsafe {
            let desc = DXGI_SWAP_CHAIN_DESC1 {
                Width: w,
                Height: h,
                Format: DXGI_FORMAT_B8G8R8A8_UNORM,
                Stereo: false.into(),
                SampleDesc: DXGI_SAMPLE_DESC {
                    Count: 1,
                    Quality: 0,
                },
                BufferUsage: DXGI_USAGE_RENDER_TARGET_OUTPUT,
                BufferCount: 2,
                Scaling: DXGI_SCALING_STRETCH,
                SwapEffect: DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL,
                AlphaMode: DXGI_ALPHA_MODE_PREMULTIPLIED,
                Flags: 0,
            };

            let swap_chain = dev
                .dxgi_factory
                .CreateSwapChainForComposition(&dev.d3d_device, &desc, None)
                .map_err(|e| format!("CreateSwapChainForComposition failed: {e}"))?;

            let dcomp_target = dcomp
                .CreateTargetForHwnd(hwnd, true)
                .map_err(|e| format!("CreateTargetForHwnd failed: {e}"))?;
            let dcomp_visual = dcomp
                .CreateVisual()
                .map_err(|e| format!("CreateVisual failed: {e}"))?;
            dcomp_visual
                .SetContent(&swap_chain)
                .map_err(|e| format!("SetContent failed: {e}"))?;
            dcomp_target
                .SetRoot(&dcomp_visual)
                .map_err(|e| format!("SetRoot failed: {e}"))?;
            dcomp
                .Commit()
                .map_err(|e| format!("DirectComposition Commit failed: {e}"))?;

            let target_bitmap = Some(
                Self::bind_backbuffer(dev, &swap_chain, dpi)
                    .map_err(|e| format!("CreateBitmapFromDxgiSurface failed: {e}"))?,
            );

            Ok(Self {
                hwnd,
                width_px: w,
                height_px: h,
                dpi: dpi.max(96.0),
                swap_chain,
                dcomp_target,
                dcomp_visual,
                target_bitmap,
            })
        }
    }

    fn bind_backbuffer(
        dev: &GfxDevice,
        swap_chain: &IDXGISwapChain1,
        dpi: f32,
    ) -> windows::core::Result<ID2D1Bitmap1> {
        unsafe {
            let surface: IDXGISurface = swap_chain.GetBuffer(0)?;
            let props = D2D1_BITMAP_PROPERTIES1 {
                pixelFormat: D2D1_PIXEL_FORMAT {
                    format: DXGI_FORMAT_B8G8R8A8_UNORM,
                    alphaMode: D2D1_ALPHA_MODE_PREMULTIPLIED,
                },
                dpiX: dpi.max(96.0),
                dpiY: dpi.max(96.0),
                bitmapOptions: D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
                ..Default::default()
            };
            dev.d2d_ctx
                .CreateBitmapFromDxgiSurface(&surface, Some(&props))
        }
    }

    /// Detaches and commits the DirectComposition target so a new `DCompSurface` can bind
    /// to the same `HWND` without hitting `DCOMPOSITION_ERROR_WINDOW_ALREADY_COMPOSED`.
    pub fn release_for_recreate(mut self, dev: &GfxDevice) {
        unsafe {
            dev.d2d_ctx.SetTarget(None);
            self.target_bitmap = None;
            let _ = self.dcomp_visual.SetContent(None);
            let _ = self.dcomp_target.SetRoot(None);
        }
        drop(self);
        if let Some(ref dcomp) = dev.dcomp_device {
            unsafe {
                let _ = dcomp.Commit();
            }
        }
    }

    /// Resizes the DXGI swap chain. Returns `Ok(true)` if the GPU device was lost and the
    /// caller should recreate both `GfxDevice` and `DCompSurface`.
    pub fn resize(
        &mut self,
        dev: &GfxDevice,
        width_px: u32,
        height_px: u32,
        dpi: f32,
    ) -> Result<bool, String> {
        let w = width_px.max(1);
        let h = height_px.max(1);
        let next_dpi = dpi.max(96.0);
        if w == self.width_px && h == self.height_px && (next_dpi - self.dpi).abs() < 0.5 {
            return Ok(false);
        }
        unsafe {
            dev.d2d_ctx.SetTarget(None);
            self.target_bitmap = None;
            if let Err(e) = self.swap_chain.ResizeBuffers(
                2,
                w,
                h,
                DXGI_FORMAT_B8G8R8A8_UNORM,
                DXGI_SWAP_CHAIN_FLAG(0),
            ) {
                if Self::is_device_lost(e.code()) {
                    return Ok(true);
                }
                self.target_bitmap = Self::bind_backbuffer(dev, &self.swap_chain, self.dpi).ok();
                return Err(format!("ResizeBuffers failed: {e}"));
            }
            match Self::bind_backbuffer(dev, &self.swap_chain, next_dpi) {
                Ok(bmp) => {
                    self.target_bitmap = Some(bmp);
                    self.width_px = w;
                    self.height_px = h;
                    self.dpi = next_dpi;
                    if let Some(ref dcomp) = dev.dcomp_device {
                        let _ = dcomp.Commit();
                    }
                    Ok(false)
                }
                Err(e) if Self::is_device_lost(e.code()) => Ok(true),
                Err(e) => Err(format!("CreateBitmapFromDxgiSurface failed: {e}")),
            }
        }
    }

    pub fn logical_size(&self) -> (f32, f32) {
        let scale = (self.dpi / 96.0).max(1.0);
        (self.width_px as f32 / scale, self.height_px as f32 / scale)
    }

    /// Renders a complete frame into the DXGI backbuffer and presents with vsync.
    /// Returns `Ok(true)` if the device was lost and caller should recreate `GfxDevice`.
    pub fn render_frame<F, R>(&mut self, dev: &GfxDevice, draw: F) -> Result<(R, bool), String>
    where
        F: FnOnce(&mut GfxCanvas<'_>, f32, f32) -> R,
    {
        let Some(ref target) = self.target_bitmap else {
            return Err("DCompSurface target bitmap missing".to_string());
        };
        let (lw, lh) = self.logical_size();

        let result = unsafe {
            dev.d2d_ctx.SetTarget(target);
            dev.d2d_ctx.SetDpi(self.dpi, self.dpi);
            dev.d2d_ctx
                .SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
            dev.d2d_ctx.SetTransform(&Matrix3x2::identity());
            dev.d2d_ctx.BeginDraw();
            let mut canvas = GfxCanvas::new(dev);
            let r = draw(&mut canvas, lw, lh);
            let end_res = dev.d2d_ctx.EndDraw(None, None);
            dev.d2d_ctx.SetTarget(None);

            if let Err(err) = end_res {
                if Self::is_device_lost(err.code()) {
                    return Ok((r, true));
                }
                return Err(format!("D2D EndDraw failed: {err}"));
            }

            let params = DXGI_PRESENT_PARAMETERS::default();
            let hr = self.swap_chain.Present1(1, DXGI_PRESENT(0), &params);
            if hr.is_err() {
                if Self::is_device_lost(hr) {
                    return Ok((r, true));
                }
                return Err(format!("DXGI Present1 failed: {:?}", hr));
            }
            r
        };
        Ok((result, false))
    }

    pub fn is_device_lost(hr: HRESULT) -> bool {
        hr == DXGI_ERROR_DEVICE_REMOVED
            || hr == DXGI_ERROR_DEVICE_RESET
            || hr == D2DERR_RECREATE_TARGET_HR
    }
}
