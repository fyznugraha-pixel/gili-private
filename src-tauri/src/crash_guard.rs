use std::fs::{create_dir_all, OpenOptions};
use std::io::Write;
use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::{Mutex, Once, OnceLock};
use std::time::{SystemTime, UNIX_EPOCH};

const MAX_CRASH_LOG_BYTES: u64 = 2 * 1024 * 1024;
const MAX_MINIDUMP_FILES: usize = 5;

static INSTALL_ONCE: Once = Once::new();
static CRASH_LOG_LOCK: Mutex<()> = Mutex::new(());
static HANDLING_FATAL: AtomicBool = AtomicBool::new(false);
static ON_PANIC_CLEANUP: OnceLock<fn()> = OnceLock::new();
static ON_SEH_RESTORE: OnceLock<fn()> = OnceLock::new();

pub fn crash_log_dir() -> Option<PathBuf> {
    let base = std::env::var_os("APPDATA").or_else(|| std::env::var_os("LOCALAPPDATA"))?;
    let dir = PathBuf::from(base).join("com.faiz.gili").join("logs");
    let _ = create_dir_all(&dir);
    Some(dir)
}

fn utc_epoch_and_iso() -> (u64, String) {
    let dur = SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .unwrap_or_default();
    let secs = dur.as_secs();
    let millis = dur.subsec_millis();
    let days = (secs / 86400) as i64;
    let rem = secs % 86400;
    let z = days + 719468;
    let era = if z >= 0 { z } else { z - 146096 } / 146097;
    let doe = (z - era * 146097) as u32;
    let yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    let mut y = yoe as i64 + era * 400;
    let doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    let mp = (5 * doy + 2) / 153;
    let d = doy - (153 * mp + 2) / 5 + 1;
    let m = if mp < 10 { mp + 3 } else { mp - 9 };
    if m <= 2 {
        y += 1;
    }
    let iso = format!(
        "{:04}-{:02}-{:02}T{:02}:{:02}:{:02}.{:03}Z",
        y,
        m,
        d,
        rem / 3600,
        (rem % 3600) / 60,
        rem % 60,
        millis
    );
    (secs, iso)
}

pub fn format_crash_entry(source: &str, detail: &str) -> String {
    let (_, iso) = utc_epoch_and_iso();
    format!(
        "[{}] v{} pid={} [{}] {}",
        iso,
        env!("CARGO_PKG_VERSION"),
        std::process::id(),
        source,
        detail.trim()
    )
}

pub fn append_crash_log(source: &str, detail: &str) {
    let _guard = CRASH_LOG_LOCK.lock().unwrap_or_else(|e| e.into_inner());
    let Some(dir) = crash_log_dir() else {
        return;
    };
    let path = dir.join("crash.log");
    if let Ok(meta) = std::fs::metadata(&path) {
        if meta.len() > MAX_CRASH_LOG_BYTES {
            let _ = std::fs::rename(&path, dir.join("crash.log.old"));
        }
    }
    if let Ok(mut file) = OpenOptions::new().create(true).append(true).open(&path) {
        let _ = writeln!(file, "{}", format_crash_entry(source, detail));
    }
}

pub fn prune_old_minidumps(dir: &Path, max_keep: usize) {
    let Ok(entries) = std::fs::read_dir(dir) else {
        return;
    };
    let mut dumps: Vec<(std::time::SystemTime, PathBuf)> = entries
        .filter_map(|e| e.ok())
        .filter_map(|e| {
            let path = e.path();
            let name = path.file_name()?.to_str()?;
            if !(name.starts_with("crash_") && name.ends_with(".dmp")) {
                return None;
            }
            let modified = e.metadata().ok()?.modified().unwrap_or(UNIX_EPOCH);
            Some((modified, path))
        })
        .collect();
    if dumps.len() <= max_keep {
        return;
    }
    dumps.sort_by(|a, b| b.0.cmp(&a.0));
    for (_, old_path) in dumps.into_iter().skip(max_keep) {
        let _ = std::fs::remove_file(old_path);
    }
}

pub fn install_crash_guards(on_panic_cleanup: fn(), on_seh_restore: fn()) {
    INSTALL_ONCE.call_once(|| {
        let _ = ON_PANIC_CLEANUP.set(on_panic_cleanup);
        let _ = ON_SEH_RESTORE.set(on_seh_restore);

        let prev_hook = std::panic::take_hook();
        std::panic::set_hook(Box::new(move |info| {
            let thread_name = std::thread::current()
                .name()
                .unwrap_or("unnamed")
                .to_string();
            let location = info
                .location()
                .map(|l| format!("{}:{}:{}", l.file(), l.line(), l.column()))
                .unwrap_or_else(|| "unknown".to_string());
            let payload = if let Some(s) = info.payload().downcast_ref::<&str>() {
                (*s).to_string()
            } else if let Some(s) = info.payload().downcast_ref::<String>() {
                s.clone()
            } else {
                "non-string panic payload".to_string()
            };
            let bt = std::backtrace::Backtrace::force_capture();
            append_crash_log(
                "rust_panic",
                &format!(
                    "thread='{}' at {} | {}\n{}",
                    thread_name, location, payload, bt
                ),
            );
            if let Some(cb) = ON_PANIC_CLEANUP.get() {
                cb();
            }
            prev_hook(info);
        }));

        #[cfg(windows)]
        unsafe {
            windows::Win32::System::Diagnostics::Debug::SetUnhandledExceptionFilter(Some(
                unhandled_exception_filter,
            ));
        }
    });
}

#[cfg(windows)]
#[repr(C, packed(4))]
struct MinidumpExceptionInfo {
    thread_id: u32,
    exception_pointers: *mut windows::Win32::System::Diagnostics::Debug::EXCEPTION_POINTERS,
    client_pointers: windows::Win32::Foundation::BOOL,
}

#[cfg(windows)]
type MiniDumpWriteDumpFn = unsafe extern "system" fn(
    h_process: windows::Win32::Foundation::HANDLE,
    process_id: u32,
    h_file: windows::Win32::Foundation::HANDLE,
    dump_type: u32,
    exception_param: *const MinidumpExceptionInfo,
    user_stream_param: *const std::ffi::c_void,
    callback_param: *const std::ffi::c_void,
) -> windows::Win32::Foundation::BOOL;

#[cfg(windows)]
unsafe fn resolve_module_info(addr: *const std::ffi::c_void) -> String {
    use windows::Win32::Foundation::HMODULE;
    use windows::Win32::System::LibraryLoader::{
        GetModuleFileNameW, GetModuleHandleExW, GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
        GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
    };

    let mut hmod = HMODULE::default();
    if GetModuleHandleExW(
        GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        windows::core::PCWSTR(addr as *const u16),
        &mut hmod,
    )
    .is_err()
        || hmod.0.is_null()
    {
        return "unknown_module".to_string();
    }
    let mut buf = [0u16; 512];
    let len = GetModuleFileNameW(hmod, &mut buf) as usize;
    let full = String::from_utf16_lossy(&buf[..len.min(buf.len())]);
    let base_name = Path::new(&full)
        .file_name()
        .and_then(|n| n.to_str())
        .unwrap_or("unknown");
    let offset = (addr as usize).saturating_sub(hmod.0 as usize);
    format!("{}+0x{:X}", base_name, offset)
}

#[cfg(windows)]
unsafe fn try_write_minidump(
    dir: &Path,
    epoch_secs: u64,
    exception_info: *const windows::Win32::System::Diagnostics::Debug::EXCEPTION_POINTERS,
) -> Option<PathBuf> {
    use std::os::windows::io::AsRawHandle;
    use windows::core::{w, PCSTR};
    use windows::Win32::Foundation::{BOOL, HANDLE};
    use windows::Win32::System::LibraryLoader::{GetProcAddress, LoadLibraryW};
    use windows::Win32::System::Threading::{GetCurrentProcess, GetCurrentProcessId, GetCurrentThreadId};

    let dbghelp = LoadLibraryW(w!("dbghelp.dll")).ok()?;
    let proc = GetProcAddress(dbghelp, PCSTR(b"MiniDumpWriteDump\0".as_ptr()))?;
    let write_dump: MiniDumpWriteDumpFn = std::mem::transmute(proc);

    let dump_path = dir.join(format!("crash_{}_{}.dmp", epoch_secs, GetCurrentProcessId()));
    let file = OpenOptions::new()
        .create(true)
        .write(true)
        .truncate(true)
        .open(&dump_path)
        .ok()?;
    let mei = MinidumpExceptionInfo {
        thread_id: GetCurrentThreadId(),
        exception_pointers: exception_info as *mut _,
        client_pointers: BOOL(0),
    };
    let ok = write_dump(
        GetCurrentProcess(),
        GetCurrentProcessId(),
        HANDLE(file.as_raw_handle()),
        0, // MiniDumpNormal
        &mei,
        std::ptr::null(),
        std::ptr::null(),
    )
    .as_bool();
    drop(file);
    if ok {
        prune_old_minidumps(dir, MAX_MINIDUMP_FILES);
        Some(dump_path)
    } else {
        let _ = std::fs::remove_file(&dump_path);
        None
    }
}

#[cfg(windows)]
unsafe extern "system" fn unhandled_exception_filter(
    exception_info: *const windows::Win32::System::Diagnostics::Debug::EXCEPTION_POINTERS,
) -> i32 {
    use windows::Win32::System::Diagnostics::Debug::EXCEPTION_CONTINUE_SEARCH;

    if HANDLING_FATAL.swap(true, Ordering::SeqCst) {
        return EXCEPTION_CONTINUE_SEARCH;
    }

    let (code, addr) = if !exception_info.is_null() && !(*exception_info).ExceptionRecord.is_null() {
        let rec = &*(*exception_info).ExceptionRecord;
        (rec.ExceptionCode.0 as u32, rec.ExceptionAddress)
    } else {
        (0u32, std::ptr::null_mut())
    };

    let mod_info = resolve_module_info(addr);
    let (epoch_secs, _) = utc_epoch_and_iso();
    let dump_note = crash_log_dir()
        .and_then(|dir| try_write_minidump(&dir, epoch_secs, exception_info))
        .map(|p| format!(" dump={}", p.display()))
        .unwrap_or_default();

    append_crash_log(
        "seh_unhandled",
        &format!(
            "code=0x{:08X} addr=0x{:X} module={}{}",
            code, addr as usize, mod_info, dump_note
        ),
    );

    if let Some(restore) = ON_SEH_RESTORE.get() {
        restore();
    }

    EXCEPTION_CONTINUE_SEARCH
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_format_crash_entry_contains_metadata() {
        let line = format_crash_entry("unit_test", "sample fault");
        assert!(line.contains("[unit_test]"));
        assert!(line.contains("sample fault"));
        assert!(line.contains(&format!("pid={}", std::process::id())));
    }

    #[test]
    fn test_prune_old_minidumps_keeps_newest() {
        let tmp = std::env::temp_dir().join(format!("gili_crash_guard_test_{}", std::process::id()));
        let _ = std::fs::remove_dir_all(&tmp);
        create_dir_all(&tmp).unwrap();

        for i in 0..7 {
            let p = tmp.join(format!("crash_100000{}_{}.dmp", i, i));
            std::fs::write(&p, b"dmp").unwrap();
            std::thread::sleep(std::time::Duration::from_millis(12));
        }
        std::fs::write(tmp.join("crash.log"), b"keep").unwrap();

        prune_old_minidumps(&tmp, 3);

        let remaining: Vec<String> = std::fs::read_dir(&tmp)
            .unwrap()
            .filter_map(|e| e.ok())
            .filter_map(|e| e.file_name().into_string().ok())
            .collect();
        let dmp_count = remaining.iter().filter(|n| n.ends_with(".dmp")).count();
        assert_eq!(dmp_count, 3);
        assert!(remaining.iter().any(|n| n == "crash.log"));

        let _ = std::fs::remove_dir_all(&tmp);
    }
}
