use winreg::enums::*;
use winreg::RegKey;

const APP_SETTINGS_PATH: &str = "Software\\Microsoft\\Windows\\CurrentVersion\\Notifications\\Settings";
const BACKUP_PATH: &str = "Software\\Gili\\ToastBannerBackup";
const GILI_ROOT_PATH: &str = "Software\\Gili";
const ACTIVE_MARKER: &str = "__active";
const MIGRATED_DEFAULT_OFF_V2: &str = "BannerDefaultOffMigratedV2";
const ABSENT: &str = "absent";

// Hides the Windows popup banner per app but keeps toasts flowing into the Action Center,
// which is where UserNotificationListener reads them from to show on Gili.
fn suppress_banners(hkcu: &RegKey) -> Result<(), String> {
    let apps = hkcu
        .open_subkey_with_flags(APP_SETTINGS_PATH, KEY_READ)
        .map_err(|e| e.to_string())?;
    let (backup, _) = hkcu.create_subkey(BACKUP_PATH).map_err(|e| e.to_string())?;

    for app_id in apps.enum_keys().flatten() {
        let Ok(app_key) = hkcu.open_subkey_with_flags(
            format!("{}\\{}", APP_SETTINGS_PATH, app_id),
            KEY_READ | KEY_SET_VALUE,
        ) else {
            continue;
        };
        if backup.get_value::<String, _>(&app_id).is_err() {
            let previous = match app_key.get_value::<u32, _>("ShowBanner") {
                Ok(v) => v.to_string(),
                Err(_) => ABSENT.to_string(),
            };
            let _ = backup.set_value(&app_id, &previous);
        }
        let _ = app_key.set_value("ShowBanner", &0u32);
    }

    backup.set_value(ACTIVE_MARKER, &"1").map_err(|e| e.to_string())
}

fn restore_banners(hkcu: &RegKey) {
    let Ok(backup) = hkcu.open_subkey_with_flags(BACKUP_PATH, KEY_READ) else {
        return;
    };
    for (app_id, _) in backup.enum_values().flatten() {
        if app_id == ACTIVE_MARKER {
            continue;
        }
        let previous = match backup.get_value::<String, _>(&app_id) {
            Ok(val) => val,
            Err(_) => continue,
        };
        let Ok(app_key) = hkcu.open_subkey_with_flags(
            format!("{}\\{}", APP_SETTINGS_PATH, app_id),
            KEY_SET_VALUE,
        ) else {
            continue;
        };
        if previous == ABSENT {
            let _ = app_key.delete_value("ShowBanner");
        } else if let Ok(v) = previous.parse::<u32>() {
            let _ = app_key.set_value("ShowBanner", &v);
        }
    }
    let _ = hkcu.delete_subkey_all(BACKUP_PATH);
}

/// Ensures "Sembunyikan Banner Windows" defaults to OFF (disabled) on startup,
/// restores any active backup from a previous session, and performs a one-time
/// cleanup of global `ShowBanner=0` values left over from older Gili versions.
pub fn init_banners_default_off() {
    let hkcu = RegKey::predef(HKEY_CURRENT_USER);

    // 1. Always restore any leftover session backup so default on startup is OFF
    if hkcu.open_subkey_with_flags(BACKUP_PATH, KEY_READ).is_ok() {
        restore_banners(&hkcu);
    }

    // 2. One-time migration: clean up global ShowBanner=0 values written by older Gili builds
    let already_migrated = hkcu
        .open_subkey_with_flags(GILI_ROOT_PATH, KEY_READ)
        .and_then(|k| k.get_value::<String, _>(MIGRATED_DEFAULT_OFF_V2))
        .map(|v| v == "1")
        .unwrap_or(false);

    if !already_migrated {
        if let Ok(apps) = hkcu.open_subkey_with_flags(APP_SETTINGS_PATH, KEY_READ) {
            for app_id in apps.enum_keys().flatten() {
                if let Ok(app_key) = hkcu.open_subkey_with_flags(
                    format!("{}\\{}", APP_SETTINGS_PATH, app_id),
                    KEY_READ | KEY_SET_VALUE,
                ) {
                    if let Ok(0u32) = app_key.get_value::<u32, _>("ShowBanner") {
                        let _ = app_key.delete_value("ShowBanner");
                    }
                }
            }
        }
        if let Ok((gili_key, _)) = hkcu.create_subkey(GILI_ROOT_PATH) {
            let _ = gili_key.set_value(MIGRATED_DEFAULT_OFF_V2, &"1");
        }
    }
}

/// Restores original ShowBanner registry values when Gili exits normally or is uninstalled.
pub fn restore_banners_on_exit() {
    let hkcu = RegKey::predef(HKEY_CURRENT_USER);
    restore_banners(&hkcu);
}

#[tauri::command]
pub fn set_windows_banners_hidden(hidden: bool) -> Result<(), String> {
    let hkcu = RegKey::predef(HKEY_CURRENT_USER);
    if hidden {
        suppress_banners(&hkcu)
    } else {
        restore_banners(&hkcu);
        Ok(())
    }
}

#[tauri::command]
pub fn get_windows_banners_hidden() -> bool {
    RegKey::predef(HKEY_CURRENT_USER)
        .open_subkey(BACKUP_PATH)
        .and_then(|key| key.get_value::<String, _>(ACTIVE_MARKER))
        .is_ok()
}
