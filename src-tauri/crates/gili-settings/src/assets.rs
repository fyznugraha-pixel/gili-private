use gili_native_gfx::canvas::GfxCanvas;
use gili_native_gfx::geometry::RectF;
use std::sync::OnceLock;

#[derive(Clone)]
pub struct DecodedImage {
    pub width: u32,
    pub height: u32,
    pub bgra_premul: Vec<u8>,
}

fn decode_premul_bgra(bytes: &[u8]) -> Option<DecodedImage> {
    let img = image::load_from_memory(bytes).ok()?.to_rgba8();
    let (w, h) = img.dimensions();
    let mut bgra = Vec::with_capacity((w * h * 4) as usize);
    for p in img.pixels() {
        let a = p[3] as u32;
        bgra.push(((p[2] as u32 * a + 127) / 255) as u8);
        bgra.push(((p[1] as u32 * a + 127) / 255) as u8);
        bgra.push(((p[0] as u32 * a + 127) / 255) as u8);
        bgra.push(p[3]);
    }
    Some(DecodedImage {
        width: w,
        height: h,
        bgra_premul: bgra,
    })
}

pub fn gili_logo_bitmap() -> Option<&'static DecodedImage> {
    static LOGO: OnceLock<Option<DecodedImage>> = OnceLock::new();
    LOGO.get_or_init(|| decode_premul_bgra(include_bytes!("../../../../public/logo/LOGO-GILI.png")))
        .as_ref()
}

pub fn saweria_logo_bitmap() -> Option<&'static DecodedImage> {
    static IMG: OnceLock<Option<DecodedImage>> = OnceLock::new();
    IMG.get_or_init(|| decode_premul_bgra(include_bytes!("../../../../public/logo/saweria.jpg")))
        .as_ref()
}

pub fn sociabuzz_logo_bitmap() -> Option<&'static DecodedImage> {
    static IMG: OnceLock<Option<DecodedImage>> = OnceLock::new();
    IMG.get_or_init(|| {
        decode_premul_bgra(include_bytes!("../../../../public/logo/sociabuzz_logo.jpg"))
    })
    .as_ref()
}

pub fn discord_logo_bitmap() -> Option<&'static DecodedImage> {
    static IMG: OnceLock<Option<DecodedImage>> = OnceLock::new();
    IMG.get_or_init(|| decode_premul_bgra(include_bytes!("../../../../public/logo/discord.webp")))
        .as_ref()
}

pub fn instagram_logo_bitmap() -> Option<&'static DecodedImage> {
    static IMG: OnceLock<Option<DecodedImage>> = OnceLock::new();
    IMG.get_or_init(|| {
        decode_premul_bgra(include_bytes!("../../../../public/logo/Instagram_icon.png"))
    })
    .as_ref()
}

pub fn qris_support_bitmap() -> Option<&'static DecodedImage> {
    static IMG: OnceLock<Option<DecodedImage>> = OnceLock::new();
    IMG.get_or_init(|| decode_premul_bgra(include_bytes!("../../../../public/qris-support.png")))
        .as_ref()
}

pub fn draw_rounded_image(
    canvas: &mut GfxCanvas<'_>,
    rect: RectF,
    radius: f32,
    img: &DecodedImage,
    opacity: f32,
) {
    let clipped = radius > 0.0 && canvas.push_clip_rounded_rect(rect, radius);
    canvas.draw_bitmap_bgra(rect, img.width, img.height, &img.bgra_premul, opacity);
    if clipped {
        canvas.pop_layer();
    }
}
