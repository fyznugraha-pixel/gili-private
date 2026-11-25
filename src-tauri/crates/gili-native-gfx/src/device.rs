use std::pin::Pin;
use windows::core::Interface;
use windows::Win32::Graphics::Direct2D::{
    D2D1CreateFactory, ID2D1Device, ID2D1DeviceContext, ID2D1Factory1,
    D2D1_DEVICE_CONTEXT_OPTIONS_NONE, D2D1_FACTORY_TYPE_SINGLE_THREADED,
};
use windows::Win32::Graphics::Direct3D::{
    D3D_DRIVER_TYPE_HARDWARE, D3D_DRIVER_TYPE_WARP, D3D_FEATURE_LEVEL_11_0,
    D3D_FEATURE_LEVEL_11_1,
};
use windows::Win32::Graphics::Direct3D11::{
    D3D11CreateDevice, ID3D11Device, D3D11_CREATE_DEVICE_BGRA_SUPPORT, D3D11_SDK_VERSION,
};
use windows::Win32::Graphics::DirectComposition::{DCompositionCreateDevice, IDCompositionDevice};
use windows::Win32::Graphics::DirectWrite::{
    DWriteCreateFactory, IDWriteFactory5, IDWriteFontCollection, IDWriteInMemoryFontFileLoader,
    DWRITE_CONTAINER_TYPE_WOFF2, DWRITE_FACTORY_TYPE_SHARED,
};
use windows::Win32::Graphics::Dxgi::{
    CreateDXGIFactory2, IDXGIAdapter1, IDXGIDevice, IDXGIFactory2, IDXGIFactory6,
    DXGI_CREATE_FACTORY_FLAGS, DXGI_GPU_PREFERENCE_MINIMUM_POWER,
};
use windows::Win32::Graphics::Direct3D::D3D_DRIVER_TYPE_UNKNOWN;

// Exact same Inter Latin weights loaded by src/main.tsx (@fontsource/inter 400..700)
const INTER_WOFF2_FONTS: &[&[u8]] = &[
    include_bytes!("../fonts/inter-latin-400-normal.woff2"),
    include_bytes!("../fonts/inter-latin-500-normal.woff2"),
    include_bytes!("../fonts/inter-latin-600-normal.woff2"),
    include_bytes!("../fonts/inter-latin-700-normal.woff2"),
];

pub struct GfxDevice {
    pub dxgi_factory: IDXGIFactory2,
    pub d3d_device: ID3D11Device,
    pub d2d_factory: ID2D1Factory1,
    pub d2d_device: ID2D1Device,
    pub d2d_ctx: ID2D1DeviceContext,
    pub dwrite_factory: IDWriteFactory5,
    pub dcomp_device: Option<IDCompositionDevice>,
    pub inter_collection: Option<IDWriteFontCollection>,
    _font_loader: Option<IDWriteInMemoryFontFileLoader>,
    _unpacked_fonts: Vec<Pin<Box<[u8]>>>,
}

impl Drop for GfxDevice {
    fn drop(&mut self) {
        // Release font collection before unregistering its in-memory loader on the shared factory.
        self.inter_collection = None;
        if let Some(loader) = self._font_loader.take() {
            unsafe {
                let _ = self.dwrite_factory.UnregisterFontFileLoader(&loader);
            }
        }
    }
}

impl GfxDevice {
    pub fn new() -> Result<Self, String> {
        let factory6: Option<IDXGIFactory6> =
            unsafe { CreateDXGIFactory2(DXGI_CREATE_FACTORY_FLAGS(0)).ok() };
        let dxgi_factory: IDXGIFactory2 = if let Some(ref f6) = factory6 {
            f6.cast()
                .map_err(|e| format!("Failed to cast IDXGIFactory2: {e}"))?
        } else {
            unsafe { CreateDXGIFactory2(DXGI_CREATE_FACTORY_FLAGS(0)) }
                .map_err(|e| format!("Failed to create IDXGIFactory2: {e}"))?
        };

        // Prefer minimum-power iGPU adapter on hybrid laptops (matches gili-widgets policy)
        let min_power_adapter: Option<IDXGIAdapter1> = unsafe {
            factory6
                .as_ref()
                .and_then(|f6| {
                    f6.EnumAdapterByGpuPreference::<IDXGIAdapter1>(
                        0,
                        DXGI_GPU_PREFERENCE_MINIMUM_POWER,
                    )
                    .ok()
                })
                .or_else(|| dxgi_factory.EnumAdapters1(0).ok())
        };

        let levels = [D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0];
        let mut d3d_opt: Option<ID3D11Device> = None;

        if let Some(ref ad) = min_power_adapter {
            let _ = unsafe {
                D3D11CreateDevice(
                    ad,
                    D3D_DRIVER_TYPE_UNKNOWN,
                    None,
                    D3D11_CREATE_DEVICE_BGRA_SUPPORT,
                    Some(&levels),
                    D3D11_SDK_VERSION,
                    Some(&mut d3d_opt),
                    None,
                    None,
                )
            };
        }
        if d3d_opt.is_none() {
            for driver in [D3D_DRIVER_TYPE_HARDWARE, D3D_DRIVER_TYPE_WARP] {
                let res = unsafe {
                    D3D11CreateDevice(
                        None,
                        driver,
                        None,
                        D3D11_CREATE_DEVICE_BGRA_SUPPORT,
                        Some(&levels),
                        D3D11_SDK_VERSION,
                        Some(&mut d3d_opt),
                        None,
                        None,
                    )
                };
                if res.is_ok() && d3d_opt.is_some() {
                    break;
                }
            }
        }

        let d3d_device =
            d3d_opt.ok_or_else(|| "Failed to create D3D11 device (hardware & WARP)".to_string())?;
        let dxgi_device: IDXGIDevice = d3d_device
            .cast()
            .map_err(|e| format!("Failed to cast IDXGIDevice: {e}"))?;

        let d2d_factory: ID2D1Factory1 = unsafe {
            D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, None)
                .map_err(|e| format!("Failed to create D2D1Factory1: {e}"))?
        };
        let d2d_device = unsafe {
            d2d_factory
                .CreateDevice(&dxgi_device)
                .map_err(|e| format!("Failed to create D2D1Device: {e}"))?
        };
        let d2d_ctx = unsafe {
            d2d_device
                .CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE)
                .map_err(|e| format!("Failed to create D2D1DeviceContext: {e}"))?
        };

        let dwrite_factory: IDWriteFactory5 = unsafe {
            DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED)
                .map_err(|e| format!("Failed to create IDWriteFactory5: {e}"))?
        };

        let dcomp_device: Option<IDCompositionDevice> =
            unsafe { DCompositionCreateDevice(&dxgi_device).ok() };

        let (inter_collection, font_loader, unpacked_fonts) =
            load_embedded_inter_collection(&dwrite_factory);

        Ok(Self {
            dxgi_factory,
            d3d_device,
            d2d_factory,
            d2d_device,
            d2d_ctx,
            dwrite_factory,
            dcomp_device,
            inter_collection,
            _font_loader: font_loader,
            _unpacked_fonts: unpacked_fonts,
        })
    }
}

fn load_embedded_inter_collection(
    factory: &IDWriteFactory5,
) -> (
    Option<IDWriteFontCollection>,
    Option<IDWriteInMemoryFontFileLoader>,
    Vec<Pin<Box<[u8]>>>,
) {
    unsafe {
        let Ok(loader) = factory.CreateInMemoryFontFileLoader() else {
            return (None, None, Vec::new());
        };
        if factory.RegisterFontFileLoader(&loader).is_err() {
            return (None, None, Vec::new());
        }
        let Ok(builder) = factory.CreateFontSetBuilder() else {
            let _ = factory.UnregisterFontFileLoader(&loader);
            return (None, None, Vec::new());
        };

        let mut unpacked_buffers: Vec<Pin<Box<[u8]>>> = Vec::with_capacity(INTER_WOFF2_FONTS.len());
        for woff2 in INTER_WOFF2_FONTS {
            let Ok(stream) = factory.UnpackFontFile(
                DWRITE_CONTAINER_TYPE_WOFF2,
                woff2.as_ptr() as *const _,
                woff2.len() as u32,
            ) else {
                continue;
            };
            let Ok(file_size) = stream.GetFileSize() else {
                continue;
            };
            if file_size == 0 || file_size > 16 * 1024 * 1024 {
                continue;
            }
            let mut frag_start: *mut core::ffi::c_void = core::ptr::null_mut();
            let mut frag_ctx: *mut core::ffi::c_void = core::ptr::null_mut();
            if stream
                .ReadFileFragment(&mut frag_start, 0, file_size, &mut frag_ctx)
                .is_err()
                || frag_start.is_null()
            {
                continue;
            }
            let bytes = core::slice::from_raw_parts(frag_start as *const u8, file_size as usize)
                .to_vec();
            stream.ReleaseFileFragment(frag_ctx);

            let pinned = Pin::new(bytes.into_boxed_slice());
            let Ok(font_file) = loader.CreateInMemoryFontFileReference(
                factory,
                pinned.as_ptr() as *const _,
                pinned.len() as u32,
                None,
            ) else {
                continue;
            };
            if builder.AddFontFile(&font_file).is_ok() {
                unpacked_buffers.push(pinned);
            }
        }

        if unpacked_buffers.is_empty() {
            let _ = factory.UnregisterFontFileLoader(&loader);
            return (None, None, Vec::new());
        }

        let Ok(font_set) = builder.CreateFontSet() else {
            let _ = factory.UnregisterFontFileLoader(&loader);
            return (None, None, Vec::new());
        };
        let Ok(coll1) = factory.CreateFontCollectionFromFontSet(&font_set) else {
            let _ = factory.UnregisterFontFileLoader(&loader);
            return (None, None, Vec::new());
        };
        let Ok(coll) = coll1.cast::<IDWriteFontCollection>() else {
            let _ = factory.UnregisterFontFileLoader(&loader);
            return (None, None, Vec::new());
        };

        (Some(coll), Some(loader), unpacked_buffers)
    }
}
