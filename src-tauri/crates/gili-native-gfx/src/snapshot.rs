use crate::canvas::GfxCanvas;
use crate::device::GfxDevice;
use image::RgbaImage;
use std::path::Path;
use windows::Foundation::Numerics::Matrix3x2;
use windows::Win32::Graphics::Direct2D::Common::{
    D2D1_ALPHA_MODE_PREMULTIPLIED, D2D1_PIXEL_FORMAT, D2D_SIZE_U,
};
use windows::Win32::Graphics::Direct2D::{
    D2D1_ANTIALIAS_MODE_PER_PRIMITIVE, D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
    D2D1_BITMAP_OPTIONS_CPU_READ, D2D1_BITMAP_OPTIONS_TARGET, D2D1_BITMAP_PROPERTIES1,
    D2D1_MAP_OPTIONS_READ, D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE,
};
use windows::Win32::Graphics::Dxgi::Common::DXGI_FORMAT_B8G8R8A8_UNORM;

/// Renders a Direct2D scene offscreen at exact WxH pixels and writes a lossless PNG.
/// Uses the exact same D2D1DeviceContext + DirectWrite Inter pipeline as live HWND windows.
pub fn render_to_png<F>(
    dev: &GfxDevice,
    width: u32,
    height: u32,
    draw_fn: F,
    out_path: &Path,
) -> Result<(), String>
where
    F: FnOnce(&mut GfxCanvas<'_>, f32, f32),
{
    let size = D2D_SIZE_U { width, height };
    let pixel_format = D2D1_PIXEL_FORMAT {
        format: DXGI_FORMAT_B8G8R8A8_UNORM,
        alphaMode: D2D1_ALPHA_MODE_PREMULTIPLIED,
    };

    let target_props = D2D1_BITMAP_PROPERTIES1 {
        pixelFormat: pixel_format,
        dpiX: 96.0,
        dpiY: 96.0,
        bitmapOptions: D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
        ..Default::default()
    };

    let staging_props = D2D1_BITMAP_PROPERTIES1 {
        pixelFormat: pixel_format,
        dpiX: 96.0,
        dpiY: 96.0,
        bitmapOptions: D2D1_BITMAP_OPTIONS_CPU_READ | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
        ..Default::default()
    };

    unsafe {
        let target_bmp = dev
            .d2d_ctx
            .CreateBitmap(size, None, 0, &target_props)
            .map_err(|e| format!("CreateBitmap(target) failed: {e}"))?;

        dev.d2d_ctx.SetTarget(&target_bmp);
        dev.d2d_ctx.SetDpi(96.0, 96.0);
        dev.d2d_ctx.SetTransform(&Matrix3x2::identity());
        dev.d2d_ctx
            .SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        dev.d2d_ctx
            .SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);

        dev.d2d_ctx.BeginDraw();
        let mut canvas = GfxCanvas::new(dev);
        draw_fn(&mut canvas, width as f32, height as f32);
        let end_res = dev.d2d_ctx.EndDraw(None, None);
        dev.d2d_ctx.SetTarget(None);
        end_res.map_err(|e| format!("EndDraw failed: {e}"))?;

        let staging_bmp = dev
            .d2d_ctx
            .CreateBitmap(size, None, 0, &staging_props)
            .map_err(|e| format!("CreateBitmap(staging) failed: {e}"))?;
        staging_bmp
            .CopyFromBitmap(None, &target_bmp, None)
            .map_err(|e| format!("CopyFromBitmap failed: {e}"))?;

        let mapped = staging_bmp
            .Map(D2D1_MAP_OPTIONS_READ)
            .map_err(|e| format!("Map staging bitmap failed: {e}"))?;

        let mut rgba = vec![0u8; (width * height * 4) as usize];
        let pitch = mapped.pitch as usize;
        let src_ptr = mapped.bits;

        for y in 0..height as usize {
            let row = core::slice::from_raw_parts(src_ptr.add(y * pitch), (width as usize) * 4);
            let dst_row = &mut rgba[y * (width as usize) * 4..(y + 1) * (width as usize) * 4];
            for x in 0..width as usize {
                let b = row[x * 4];
                let g = row[x * 4 + 1];
                let r = row[x * 4 + 2];
                let a = row[x * 4 + 3];
                if a == 255 || a == 0 {
                    dst_row[x * 4] = r;
                    dst_row[x * 4 + 1] = g;
                    dst_row[x * 4 + 2] = b;
                    dst_row[x * 4 + 3] = a;
                } else {
                    let af = a as f32 / 255.0;
                    dst_row[x * 4] = ((r as f32 / af).round().min(255.0)) as u8;
                    dst_row[x * 4 + 1] = ((g as f32 / af).round().min(255.0)) as u8;
                    dst_row[x * 4 + 2] = ((b as f32 / af).round().min(255.0)) as u8;
                    dst_row[x * 4 + 3] = a;
                }
            }
        }

        let _ = staging_bmp.Unmap();

        if let Some(parent) = out_path.parent() {
            std::fs::create_dir_all(parent)
                .map_err(|e| format!("create_dir_all failed: {e}"))?;
        }
        let img = RgbaImage::from_raw(width, height, rgba)
            .ok_or_else(|| "Failed to construct RgbaImage".to_string())?;
        img.save(out_path)
            .map_err(|e| format!("Failed to save PNG {:?}: {e}", out_path))?;
    }

    Ok(())
}
