use std::path::Path;

use windows::Win32::Foundation::HWND;
use windows::Win32::UI::Shell::{DragAcceptFiles, DragFinish, DragQueryFileW, HDROP};

use crate::widget_state::mutations::add_shelf_files;
use crate::widget_state::ShelfFileWidgetItem;

pub fn enable_drop_files(hwnd: HWND) {
    if !hwnd.0.is_null() {
        unsafe { DragAcceptFiles(hwnd, true); }
    }
}

pub fn extract_dropped_paths(hdrop: HDROP) -> Vec<String> {
    let count = unsafe { DragQueryFileW(hdrop, 0xFFFF_FFFF, None) };
    let mut paths = Vec::with_capacity(count as usize);
    for i in 0..count {
        let len = unsafe { DragQueryFileW(hdrop, i, None) };
        if len == 0 {
            continue;
        }
        let mut buf = vec![0u16; (len + 1) as usize];
        let written = unsafe { DragQueryFileW(hdrop, i, Some(&mut buf)) };
        if written > 0 {
            paths.push(String::from_utf16_lossy(&buf[..written as usize]));
        }
    }
    unsafe { DragFinish(hdrop); }
    paths
}

pub fn add_paths_to_shelf(paths: Vec<String>) -> bool {
    let items: Vec<ShelfFileWidgetItem> = paths
        .into_iter()
        .filter_map(|p| {
            let path = Path::new(&p);
            let meta = std::fs::metadata(path).ok()?;
            let name = path.file_name()?.to_string_lossy().into_owned();
            let ext = path.extension().map(|e| e.to_string_lossy().to_ascii_lowercase()).unwrap_or_default();
            Some(ShelfFileWidgetItem {
                id: String::new(),
                name,
                path: p,
                ext,
                size_bytes: meta.len(),
                added_at_ms: 0,
            })
        })
        .collect();
    if items.is_empty() {
        return false;
    }
    add_shelf_files(items);
    true
}

pub fn handle_drop_files(hdrop: HDROP) -> bool {
    let paths = extract_dropped_paths(hdrop);
    if !add_paths_to_shelf(paths) {
        return false;
    }
    super::expand_native_notch(Some("drop_shelf"));
    true
}
