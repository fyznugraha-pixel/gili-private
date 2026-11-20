use windows::core::{HSTRING, Result};
use windows::System::DispatcherQueueController;
use windows::Win32::Foundation::HWND;
use windows::Win32::System::LibraryLoader::GetModuleHandleW;
use windows::Win32::System::WinRT::{
    CreateDispatcherQueueController, DispatcherQueueOptions, RoInitialize, DQTAT_COM_STA,
    DQTYPE_THREAD_CURRENT, RO_INIT_SINGLETHREADED,
};
use windows::Win32::UI::WindowsAndMessaging::{
    CreateWindowExW, GetWindowLongW, LoadCursorW, RegisterClassW, SetWindowLongW, SetWindowPos,
    CS_HREDRAW, CS_VREDRAW, GWL_EXSTYLE, HMENU, HWND_TOPMOST, IDC_ARROW, SWP_FRAMECHANGED,
    SWP_NOACTIVATE, SWP_NOMOVE, SWP_NOSIZE, SWP_NOZORDER, SWP_SHOWWINDOW, WM_APP, WNDCLASSW,
    WNDPROC, WS_EX_NOACTIVATE, WS_EX_NOREDIRECTIONBITMAP, WS_EX_TOOLWINDOW, WS_EX_TOPMOST,
    WS_EX_TRANSPARENT, WS_POPUP,
};

pub const WM_APP_SYNC: u32 = WM_APP + 1;

pub fn init_sta_and_dispatcher_queue() -> Result<DispatcherQueueController> {
    unsafe {
        let _ = RoInitialize(RO_INIT_SINGLETHREADED);
        let opts = DispatcherQueueOptions {
            dwSize: std::mem::size_of::<DispatcherQueueOptions>() as u32,
            threadType: DQTYPE_THREAD_CURRENT,
            apartmentType: DQTAT_COM_STA,
        };
        CreateDispatcherQueueController(opts)
    }
}

#[allow(clippy::too_many_arguments)]
pub fn create_composited_overlay_window(
    class_name: &str,
    title: &str,
    wnd_proc: WNDPROC,
    x: i32,
    y: i32,
    w: i32,
    h: i32,
    click_through: bool,
) -> Result<HWND> {
    let cls_h = HSTRING::from(class_name);
    let title_h = HSTRING::from(title);

    unsafe {
        let hinst = GetModuleHandleW(None)?;
        let wc = WNDCLASSW {
            style: CS_HREDRAW | CS_VREDRAW,
            lpfnWndProc: wnd_proc,
            hInstance: hinst.into(),
            hCursor: LoadCursorW(None, IDC_ARROW).unwrap_or_default(),
            lpszClassName: windows::core::PCWSTR(cls_h.as_ptr()),
            ..Default::default()
        };
        let _ = RegisterClassW(&wc);

        let mut ex_style =
            WS_EX_NOREDIRECTIONBITMAP | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE;
        if click_through {
            ex_style |= WS_EX_TRANSPARENT;
        }

        CreateWindowExW(
            ex_style,
            &cls_h,
            &title_h,
            WS_POPUP,
            x,
            y,
            w.max(1),
            h.max(1),
            HWND::default(),
            HMENU::default(),
            hinst,
            None,
        )
    }
}

pub fn move_resize_topmost(hwnd: HWND, x: i32, y: i32, w: i32, h: i32, show: bool) {
    if hwnd.0.is_null() {
        return;
    }
    let mut flags = SWP_NOACTIVATE;
    if show {
        flags |= SWP_SHOWWINDOW;
    }
    unsafe {
        let _ = SetWindowPos(hwnd, HWND_TOPMOST, x, y, w.max(1), h.max(1), flags);
    }
}

pub fn set_click_through(hwnd: HWND, click_through: bool) {
    if hwnd.0.is_null() {
        return;
    }
    unsafe {
        let current = GetWindowLongW(hwnd, GWL_EXSTYLE);
        let transparent_bit = WS_EX_TRANSPARENT.0 as i32;
        let next = if click_through {
            current | transparent_bit
        } else {
            current & !transparent_bit
        };
        if next != current {
            SetWindowLongW(hwnd, GWL_EXSTYLE, next);
            let _ = SetWindowPos(
                hwnd,
                HWND::default(),
                0,
                0,
                0,
                0,
                SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED,
            );
        }
    }
}
