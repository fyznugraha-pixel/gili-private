use std::path::{Path, PathBuf};
use std::time::{SystemTime, UNIX_EPOCH};

use windows::core::w;
use windows::Win32::Foundation::{GlobalFree, HANDLE};
use windows::Win32::Graphics::Gdi::{BITMAPINFOHEADER, BI_RGB};
use windows::Win32::System::DataExchange::{
    CloseClipboard, EmptyClipboard, OpenClipboard, RegisterClipboardFormatW, SetClipboardData,
};
use windows::Win32::System::Memory::{GlobalAlloc, GlobalLock, GlobalUnlock, GMEM_MOVEABLE};

use crate::native_d2d::RectF;

use super::card_render::{card_aspect_size, render_lyrics_card};
use super::offscreen_d2d::OffscreenD2dTarget;
use super::state::{LyricsShareData, StudioUiState};

const CF_DIB_FMT: u32 = 8;

pub fn resolve_saved_cards_dir() -> PathBuf {
    if let Ok(profile) = std::env::var("USERPROFILE") {
        let pic = PathBuf::from(&profile).join("Pictures").join("Gili Lyrics");
        if std::fs::create_dir_all(&pic).is_ok() {
            return pic;
        }
        let dl = PathBuf::from(profile).join("Downloads").join("Gili Lyrics");
        if std::fs::create_dir_all(&dl).is_ok() {
            return dl;
        }
    }
    std::env::temp_dir().join("gili_lyrics_cards")
}

pub fn sanitize_png_filename(hint: &str) -> String {
    let base = hint.trim().strip_suffix(".png").unwrap_or(hint.trim());
    let cleaned: String = base
        .chars()
        .map(|c| if c.is_control() || matches!(c, '<' | '>' | ':' | '"' | '/' | '\\' | '|' | '?' | '*') { '_' } else { c })
        .collect();
    let compact: String = cleaned.split_whitespace().collect::<Vec<_>>().join(" ");
    let stem: String = compact.trim_matches(&['.', '_', ' '][..]).chars().take(64).collect();
    if stem.is_empty() { "gili-lyrics-card.png".into() } else { format!("{}.png", stem) }
}

pub fn pick_unique_file_path(dir: &Path, filename: &str) -> PathBuf {
    let cand = dir.join(filename);
    if !cand.exists() { return cand; }
    let stem = filename.strip_suffix(".png").unwrap_or(filename);
    for idx in 2..=999 {
        let p = dir.join(format!("{} ({}).png", stem, idx));
        if !p.exists() { return p; }
    }
    let ts = SystemTime::now().duration_since(UNIX_EPOCH).unwrap_or_default().as_millis();
    dir.join(format!("{}_{}.png", stem, ts))
}

pub fn render_high_res_card(data: &LyricsShareData, ui: &StudioUiState) -> Result<(Vec<u8>, Vec<u8>, u32, u32), String> {
    let (w, h) = card_aspect_size(ui.ratio, 1080);
    let mut target = OffscreenD2dTarget::new(w, h)?;
    render_lyrics_card(&mut target, RectF::new(0.0, 0.0, w as f32, h as f32), 0.0, data, ui);
    target.finish_png_and_rgba()
}

pub fn save_card_png(data: &LyricsShareData, ui: &StudioUiState) -> Result<String, String> {
    let (png_bytes, _, _, _) = render_high_res_card(data, ui)?;
    let dir = resolve_saved_cards_dir();
    std::fs::create_dir_all(&dir).map_err(|e| e.to_string())?;
    let hint = match (data.artist.trim(), data.title.trim()) {
        ("", "") => "Gili Lyrics Card".into(),
        ("", t) | (t, "") => format!("{} - Gili Lyrics", t),
        (a, t) => format!("{} - {} - Gili Lyrics", a, t),
    };
    let target = pick_unique_file_path(&dir, &sanitize_png_filename(&hint));
    std::fs::write(&target, &png_bytes).map_err(|e| e.to_string())?;
    Ok(target.to_string_lossy().to_string())
}

pub fn build_dib_payload(rgba: &[u8], w: u32, h: u32) -> Vec<u8> {
    let hdr_sz = std::mem::size_of::<BITMAPINFOHEADER>();
    let img_bytes = (w as usize) * (h as usize) * 4;
    let mut out = vec![0u8; hdr_sz + img_bytes];
    let hdr = BITMAPINFOHEADER {
        biSize: hdr_sz as u32,
        biWidth: w as i32,
        biHeight: h as i32,
        biPlanes: 1,
        biBitCount: 32,
        biCompression: BI_RGB.0,
        biSizeImage: img_bytes as u32,
        ..Default::default()
    };
    unsafe {
        std::ptr::copy_nonoverlapping(&hdr as *const _ as *const u8, out.as_mut_ptr(), hdr_sz);
    }
    let stride = w as usize * 4;
    for y in 0..h as usize {
        let src_row = &rgba[(h as usize - 1 - y) * stride..(h as usize - y) * stride];
        let dst_row = &mut out[hdr_sz + y * stride..hdr_sz + (y + 1) * stride];
        for (s, d) in src_row.chunks_exact(4).zip(dst_row.chunks_exact_mut(4)) {
            d[0] = s[2];
            d[1] = s[1];
            d[2] = s[0];
            d[3] = s[3];
        }
    }
    out
}

fn alloc_clipboard_bytes(fmt: u32, bytes: &[u8]) -> bool {
    unsafe {
        let Ok(hmem) = GlobalAlloc(GMEM_MOVEABLE, bytes.len()) else { return false; };
        let ptr = GlobalLock(hmem) as *mut u8;
        if ptr.is_null() {
            let _ = GlobalFree(hmem);
            return false;
        }
        std::ptr::copy_nonoverlapping(bytes.as_ptr(), ptr, bytes.len());
        let _ = GlobalUnlock(hmem);
        let ok = SetClipboardData(fmt, HANDLE(hmem.0)).is_ok();
        if !ok { let _ = GlobalFree(hmem); }
        ok
    }
}

pub fn copy_card_to_clipboard(data: &LyricsShareData, ui: &StudioUiState) -> Result<(), String> {
    let (png_bytes, rgba, w, h) = render_high_res_card(data, ui)?;
    let dib = build_dib_payload(&rgba, w, h);
    unsafe {
        OpenClipboard(None).map_err(|_| "Failed to open clipboard".to_string())?;
        let _ = EmptyClipboard();
        let png_fmt = RegisterClipboardFormatW(w!("PNG"));
        let ok_png = if png_fmt != 0 { alloc_clipboard_bytes(png_fmt, &png_bytes) } else { false };
        let ok_dib = alloc_clipboard_bytes(CF_DIB_FMT, &dib);
        let _ = CloseClipboard();
        if ok_png || ok_dib { Ok(()) } else { Err("Clipboard write failed".into()) }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use super::super::state::CardRatio;

    #[test]
    fn sanitizes_filename_and_computes_export_dimensions() {
        assert_eq!(sanitize_png_filename("A: / B?*C.png"), "A_ _ B__C.png");
        assert_eq!(sanitize_png_filename("  ... "), "gili-lyrics-card.png");
        assert_eq!(card_aspect_size(CardRatio::Square1x1, 1080), (1080, 1080));
        assert_eq!(card_aspect_size(CardRatio::Portrait4x5, 1080), (1080, 1350));
        assert_eq!(card_aspect_size(CardRatio::Story9x16, 1080), (1080, 1920));
    }

    #[test]
    fn builds_bottom_up_dib_payload_with_bgra_pixels() {
        let rgba = [255, 0, 0, 255, 0, 0, 255, 255]; // 1x2: top=red, bottom=blue
        let dib = build_dib_payload(&rgba, 1, 2);
        let hdr_sz = std::mem::size_of::<BITMAPINFOHEADER>();
        assert_eq!(dib.len(), hdr_sz + 8);
        assert_eq!(&dib[hdr_sz..hdr_sz + 4], &[255, 0, 0, 255]); // bottom row first (blue in BGRA)
        assert_eq!(&dib[hdr_sz + 4..hdr_sz + 8], &[0, 0, 255, 255]); // top row second (red in BGRA)
    }
}
