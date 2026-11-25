use gili_core::config::feature_flags::NativeMigrationFlags;
use std::fs;
use std::path::PathBuf;
use std::sync::{Mutex, OnceLock};
use tauri::{AppHandle, Emitter, Manager};

static FLAGS_CACHE: OnceLock<Mutex<NativeMigrationFlags>> = OnceLock::new();

fn flags_file_path() -> PathBuf {
    let base = std::env::var("APPDATA").unwrap_or_else(|_| ".".to_string());
    PathBuf::from(base)
        .join("com.faiz.gili")
        .join("native_migration_flags.json")
}

fn load_flags_from_disk() -> NativeMigrationFlags {
    let Ok(raw) = fs::read_to_string(flags_file_path()) else {
        return NativeMigrationFlags::default();
    };
    serde_json::from_str::<NativeMigrationFlags>(&raw).unwrap_or_default()
}

fn persist_flags_to_disk(flags: &NativeMigrationFlags) {
    let path = flags_file_path();
    if let Some(parent) = path.parent() {
        let _ = fs::create_dir_all(parent);
    }
    if let Ok(json) = serde_json::to_string_pretty(flags) {
        let _ = fs::write(path, json);
    }
}

fn store() -> &'static Mutex<NativeMigrationFlags> {
    FLAGS_CACHE.get_or_init(|| Mutex::new(load_flags_from_disk()))
}

pub fn current_flags() -> NativeMigrationFlags {
    store().lock().map(|g| g.clone()).unwrap_or_default()
}

pub fn is_native_standby_enabled() -> bool {
    if let Ok(env_val) = std::env::var("GILI_NATIVE_STANDBY") {
        let v = env_val.trim();
        if v == "1" || v.eq_ignore_ascii_case("true") {
            return true;
        }
        if v == "0" || v.eq_ignore_ascii_case("false") {
            return false;
        }
    }
    current_flags().native_standby
}

pub fn is_native_miniplayer_enabled() -> bool {
    if let Ok(env_val) = std::env::var("GILI_NATIVE_MINIPLAYER") {
        let v = env_val.trim();
        if v == "1" || v.eq_ignore_ascii_case("true") {
            return true;
        }
        if v == "0" || v.eq_ignore_ascii_case("false") {
            return false;
        }
    }
    current_flags().native_miniplayer
}

pub fn is_native_taskbar_enabled() -> bool {
    if let Ok(env_val) = std::env::var("GILI_NATIVE_TASKBAR") {
        let v = env_val.trim();
        if v == "1" || v.eq_ignore_ascii_case("true") {
            return true;
        }
        if v == "0" || v.eq_ignore_ascii_case("false") {
            return false;
        }
    }
    current_flags().native_taskbar
}

pub fn is_native_flyouts_enabled() -> bool {
    if let Ok(env_val) = std::env::var("GILI_NATIVE_FLYOUTS") {
        let v = env_val.trim();
        if v == "1" || v.eq_ignore_ascii_case("true") {
            return true;
        }
        if v == "0" || v.eq_ignore_ascii_case("false") {
            return false;
        }
    }
    current_flags().native_flyouts
}

pub fn is_native_notch_enabled() -> bool {
    if let Ok(env_val) = std::env::var("GILI_NATIVE_NOTCH") {
        let v = env_val.trim();
        if v == "1" || v.eq_ignore_ascii_case("true") {
            return true;
        }
        if v == "0" || v.eq_ignore_ascii_case("false") {
            return false;
        }
    }
    current_flags().native_notch
}

pub fn is_native_settings_enabled() -> bool {
    if let Ok(env_val) = std::env::var("GILI_NATIVE_SETTINGS") {
        let v = env_val.trim();
        if v == "1" || v.eq_ignore_ascii_case("true") {
            return true;
        }
        if v == "0" || v.eq_ignore_ascii_case("false") {
            return false;
        }
    }
    current_flags().native_settings
}

pub fn effective_flags() -> NativeMigrationFlags {
    NativeMigrationFlags {
        native_standby: is_native_standby_enabled(),
        native_miniplayer: is_native_miniplayer_enabled(),
        native_taskbar: is_native_taskbar_enabled(),
        native_flyouts: is_native_flyouts_enabled(),
        native_notch: is_native_notch_enabled(),
        native_settings: is_native_settings_enabled(),
    }
}

fn reconcile_flag_transitions(
    app: &AppHandle,
    prev: &NativeMigrationFlags,
    next: &NativeMigrationFlags,
) {
    if next.native_notch != prev.native_notch {
        if next.native_notch {
            for (label, w) in app.webview_windows() {
                if label == "main" || label.starts_with("notch_secondary_") {
                    let _ = w.destroy();
                }
            }
            crate::notch_native_bridge::init_native_notch_on_startup(app);
        } else {
            crate::notch_native_bridge::destroy_native();
            let app_bg = app.clone();
            std::thread::spawn(move || {
                let _ = crate::ensure_webview_main_window(&app_bg);
            });
        }
    }

    if next.native_taskbar != prev.native_taskbar {
        if next.native_taskbar {
            for (label, w) in app.webview_windows() {
                if crate::navbar_window::is_navbar_window_label(&label) {
                    let _ = w.destroy();
                }
            }
        } else {
            crate::taskbar_native_bridge::destroy_native();
        }
        if crate::navbar_window::is_navbar_enabled() && crate::store_license::can_use_taskbar() {
            crate::navbar_window::show_or_create_navbar_window(app);
        }
    }

    if !next.native_flyouts && !next.native_taskbar {
        crate::flyouts_native_bridge::stop_ambient_sound(Some(app));
        crate::flyouts_native_bridge::destroy_native();
    } else if !next.native_flyouts && prev.native_flyouts {
        crate::flyouts_native_bridge::stop_ambient_sound(Some(app));
        crate::flyouts_native_bridge::close_native_flyout();
    }

    if next.native_settings != prev.native_settings {
        if next.native_settings {
            let had_webview = app.get_webview_window("settings").is_some();
            if let Some(w) = app.get_webview_window("settings") {
                let _ = w.destroy();
            }
            if had_webview {
                crate::settings_native_bridge::show_native_settings(app, None);
            }
        } else {
            let had_native = crate::settings_native_bridge::is_native_visible();
            crate::settings_native_bridge::destroy_native();
            if had_native {
                crate::show_or_create_settings_window(app, None);
            }
        }
    }

    if next.native_miniplayer != prev.native_miniplayer {
        if next.native_miniplayer {
            if let Some(w) = app.get_webview_window("miniplayer") {
                let _ = w.destroy();
            }
        } else {
            crate::miniplayer_native_bridge::destroy_native();
        }
    }

    if next.native_standby != prev.native_standby {
        if next.native_standby {
            if let Some(w) = app.get_webview_window("standby") {
                let _ = w.destroy();
            }
        } else {
            crate::standby_window::native_bridge::destroy_native();
        }
    }
}

#[tauri::command]
pub fn get_native_migration_flags() -> NativeMigrationFlags {
    effective_flags()
}

#[tauri::command]
pub fn set_native_migration_flags(
    app: AppHandle,
    flags: NativeMigrationFlags,
) -> NativeMigrationFlags {
    let prev = effective_flags();
    if let Ok(mut guard) = store().lock() {
        *guard = flags.clone();
    }
    persist_flags_to_disk(&flags);
    let next = effective_flags();
    reconcile_flag_transitions(&app, &prev, &next);
    let _ = app.emit("gili:native-flags-updated", &next);
    next
}
