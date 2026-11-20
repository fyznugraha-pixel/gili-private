use windows::core::HRESULT;
use windows::Win32::Foundation::{BOOL, LPARAM, RECT};
use windows::Win32::Graphics::Gdi::{
    EnumDisplayMonitors, GetMonitorInfoW, HDC, HMONITOR, MONITORINFO, MONITORINFOEXW,
};

const MONITORINFOF_PRIMARY_FLAG: u32 = 1;
const MDT_EFFECTIVE_DPI: i32 = 0;

#[link(name = "shcore")]
extern "system" {
    fn GetDpiForMonitor(
        hmonitor: HMONITOR,
        dpi_type: i32,
        dpi_x: *mut u32,
        dpi_y: *mut u32,
    ) -> HRESULT;
}

#[derive(Clone, Debug, PartialEq)]
pub struct MonitorRectInfo {
    pub id: String,
    pub name: String,
    pub x: i32,
    pub y: i32,
    pub width: i32,
    pub height: i32,
    pub work_x: i32,
    pub work_y: i32,
    pub work_width: i32,
    pub work_height: i32,
    pub dpi: f32,
    pub scale_factor: f32,
    pub is_primary: bool,
}

unsafe extern "system" fn enum_monitor_proc(
    hmon: HMONITOR,
    _hdc: HDC,
    _rect: *mut RECT,
    lparam: LPARAM,
) -> BOOL {
    let out = &mut *(lparam.0 as *mut Vec<MonitorRectInfo>);
    let mut mi = MONITORINFOEXW::default();
    mi.monitorInfo.cbSize = std::mem::size_of::<MONITORINFOEXW>() as u32;

    if GetMonitorInfoW(hmon, &mut mi as *mut _ as *mut MONITORINFO).as_bool() {
        let rc = mi.monitorInfo.rcMonitor;
        let work = mi.monitorInfo.rcWork;
        let end = mi
            .szDevice
            .iter()
            .position(|&c| c == 0)
            .unwrap_or(mi.szDevice.len());
        let dev_name = String::from_utf16_lossy(&mi.szDevice[..end]);

        let mut dpi_x: u32 = 96;
        let mut dpi_y: u32 = 96;
        let _ = GetDpiForMonitor(hmon, MDT_EFFECTIVE_DPI, &mut dpi_x, &mut dpi_y);
        let dpi = if dpi_x > 0 { dpi_x as f32 } else { 96.0 };

        out.push(MonitorRectInfo {
            id: dev_name.clone(),
            name: dev_name,
            x: rc.left,
            y: rc.top,
            width: rc.right - rc.left,
            height: rc.bottom - rc.top,
            work_x: work.left,
            work_y: work.top,
            work_width: work.right - work.left,
            work_height: work.bottom - work.top,
            dpi,
            scale_factor: dpi / 96.0,
            is_primary: (mi.monitorInfo.dwFlags & MONITORINFOF_PRIMARY_FLAG) != 0,
        });
    }
    BOOL(1)
}

pub fn enumerate_monitors() -> Vec<MonitorRectInfo> {
    let mut monitors = Vec::new();
    unsafe {
        let ptr = &mut monitors as *mut Vec<MonitorRectInfo> as isize;
        let _ = EnumDisplayMonitors(HDC::default(), None, Some(enum_monitor_proc), LPARAM(ptr));
    }
    monitors
}

fn normalize_monitor_id(raw: &str) -> String {
    raw.trim().trim_start_matches(r"\\.\").to_ascii_lowercase()
}

pub fn resolve_monitor_by_id<'a>(
    monitors: &'a [MonitorRectInfo],
    id: Option<&str>,
) -> Option<&'a MonitorRectInfo> {
    if monitors.is_empty() {
        return None;
    }
    if let Some(target) = id.map(normalize_monitor_id).filter(|s| !s.is_empty()) {
        if let Some(found) = monitors
            .iter()
            .find(|m| normalize_monitor_id(&m.id) == target || normalize_monitor_id(&m.name) == target)
        {
            return Some(found);
        }
    }
    monitors
        .iter()
        .find(|m| m.is_primary)
        .or_else(|| monitors.first())
}

#[cfg(test)]
mod tests {
    use super::*;

    fn mon(id: &str, x: i32, primary: bool) -> MonitorRectInfo {
        MonitorRectInfo {
            id: id.to_string(),
            name: id.to_string(),
            x,
            y: 0,
            width: 1920,
            height: 1080,
            work_x: x,
            work_y: 0,
            work_width: 1920,
            work_height: 1032,
            dpi: 96.0,
            scale_factor: 1.0,
            is_primary: primary,
        }
    }

    #[test]
    fn resolves_by_normalized_id_or_falls_back_to_primary() {
        let list = vec![
            mon(r"\\.\DISPLAY2", 1920, false),
            mon(r"\\.\DISPLAY1", 0, true),
        ];
        assert_eq!(
            resolve_monitor_by_id(&list, Some("display2")).map(|m| m.x),
            Some(1920)
        );
        assert_eq!(
            resolve_monitor_by_id(&list, Some("DISPLAY9")).map(|m| m.x),
            Some(0)
        );
        assert_eq!(resolve_monitor_by_id(&list, None).map(|m| m.x), Some(0));
        assert!(resolve_monitor_by_id(&[], None).is_none());
    }
}
