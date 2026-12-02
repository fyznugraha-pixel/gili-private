use std::sync::Mutex;
use winreg::enums::*;
use winreg::RegKey;

static BANNER_REG_LOCK: Mutex<()> = Mutex::new(());

const APP_SETTINGS_PATH: &str = "Software\\Microsoft\\Windows\\CurrentVersion\\Notifications\\Settings";
const BACKUP_PATH: &str = "Software\\Gili\\ToastBannerBackup";
const PREF_PATH: &str = "Software\\Gili\\Preferences";
const PREF_VALUE_NAME: &str = "HideWindowsBanners";
const ACTIVE_MARKER: &str = "__active";
const ABSENT: &str = "absent";

fn is_valid_app_subkey_path(app_id: &str) -> bool {
    if app_id.is_empty()
        || app_id.starts_with('\\')
        || app_id.ends_with('\\')
        || app_id.contains('\0')
        || app_id.contains("\\\\")
    {
        return false;
    }
    !app_id.split('\\').any(|seg| seg.is_empty() || seg == "." || seg == "..")
}

// Hides the Windows popup banner per app but keeps toasts flowing into the Action Center,
// which is where UserNotificationListener reads them from to show on Gili.
fn suppress_single_app(hkcu: &RegKey, backup: &RegKey, app_id: &str) {
    if !is_valid_app_subkey_path(app_id) {
        return;
    }
    let Ok(app_key) = hkcu.open_subkey_with_flags(
        format!("{}\\{}", APP_SETTINGS_PATH, app_id),
        KEY_READ | KEY_SET_VALUE,
    ) else {
        return;
    };
    let has_backup = if backup.get_value::<String, _>(app_id).is_ok() {
        true
    } else {
        let previous = match app_key.get_value::<u32, _>("ShowBanner") {
            Ok(v) => v.to_string(),
            Err(_) => ABSENT.to_string(),
        };
        backup.set_value(app_id, &previous).is_ok()
    };
    if has_backup {
        let _ = app_key.set_value("ShowBanner", &0u32);
    }
}

fn collect_app_subkeys(
    hkcu: &RegKey,
    rel_prefix: &str,
    depth: usize,
    out: &mut Vec<String>,
) {
    if depth > 8 {
        return;
    }
    let full_path = if rel_prefix.is_empty() {
        APP_SETTINGS_PATH.to_string()
    } else {
        format!("{}\\{}", APP_SETTINGS_PATH, rel_prefix)
    };
    let Ok(key) = hkcu.open_subkey_with_flags(&full_path, KEY_READ) else {
        return;
    };
    let children: Vec<String> = key.enum_keys().flatten().collect();
    if children.is_empty() {
        if !rel_prefix.is_empty() {
            out.push(rel_prefix.to_string());
        }
        return;
    }
    // Some AUMIDs (e.g. path-based Win32 apps under {GUID}\Folder\app.exe) are stored as nested subkeys.
    if !rel_prefix.is_empty() && key.enum_values().next().is_some() {
        out.push(rel_prefix.to_string());
    }
    for child in children {
        let next_rel = if rel_prefix.is_empty() {
            child
        } else {
            format!("{}\\{}", rel_prefix, child)
        };
        collect_app_subkeys(hkcu, &next_rel, depth + 1, out);
    }
}

fn suppress_banners(hkcu: &RegKey) -> Result<(), String> {
    let _apps = hkcu
        .open_subkey_with_flags(APP_SETTINGS_PATH, KEY_READ)
        .map_err(|e| e.to_string())?;
    let (backup, _) = hkcu.create_subkey(BACKUP_PATH).map_err(|e| e.to_string())?;

    let mut app_paths = Vec::new();
    collect_app_subkeys(hkcu, "", 0, &mut app_paths);
    for app_id in app_paths {
        suppress_single_app(hkcu, &backup, &app_id);
    }

    backup.set_value(ACTIVE_MARKER, &"1").map_err(|e| e.to_string())
}

/// Ensures newly appearing apps (created in Notifications\Settings after the user toggled
/// "Move Windows notifications to Gili") also get backed up and have ShowBanner=0 applied.
pub fn suppress_app_if_active(app_id: &str) {
    if !is_valid_app_subkey_path(app_id) {
        return;
    }
    let _guard = BANNER_REG_LOCK.lock().unwrap_or_else(|e| e.into_inner());
    let hkcu = RegKey::predef(HKEY_CURRENT_USER);
    if !read_hide_banners_pref(&hkcu) || !is_suppression_active(&hkcu) {
        return;
    }
    let Ok(backup) = hkcu.open_subkey_with_flags(BACKUP_PATH, KEY_READ | KEY_SET_VALUE) else {
        return;
    };
    if backup.get_value::<String, _>(app_id).is_ok() {
        return;
    }
    suppress_single_app(&hkcu, &backup, app_id);
}

fn restore_banners(hkcu: &RegKey) {
    let Ok(backup) = hkcu.open_subkey_with_flags(BACKUP_PATH, KEY_READ | KEY_SET_VALUE) else {
        return;
    };
    let mut all_restored = true;
    let entries: Vec<String> = backup
        .enum_values()
        .flatten()
        .map(|(app_id, _)| app_id)
        .collect();

    for app_id in entries {
        if app_id == ACTIVE_MARKER {
            continue;
        }
        let previous = match backup.get_value::<String, _>(&app_id) {
            Ok(val) => val,
            Err(_) => {
                all_restored = false;
                continue;
            }
        };
        let app_key = match hkcu.open_subkey_with_flags(
            format!("{}\\{}", APP_SETTINGS_PATH, app_id),
            KEY_SET_VALUE,
        ) {
            Ok(k) => k,
            Err(err) => {
                if err.kind() == std::io::ErrorKind::NotFound {
                    let _ = backup.delete_value(&app_id);
                } else {
                    all_restored = false;
                }
                continue;
            }
        };
        let restored = if previous == ABSENT {
            match app_key.delete_value("ShowBanner") {
                Ok(()) => true,
                Err(err) => err.kind() == std::io::ErrorKind::NotFound,
            }
        } else if let Ok(v) = previous.parse::<u32>() {
            app_key.set_value("ShowBanner", &v).is_ok()
        } else {
            false
        };

        if restored {
            let _ = backup.delete_value(&app_id);
        } else {
            all_restored = false;
        }
    }

    if all_restored {
        let _ = hkcu.delete_subkey_all(BACKUP_PATH);
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
enum StartupBannerAction {
    Suppress,
    RestoreOrphanBackup,
    Noop,
}

fn decide_startup_banner_action(
    pref_enabled: bool,
    has_active_backup: bool,
) -> StartupBannerAction {
    if pref_enabled {
        StartupBannerAction::Suppress
    } else if has_active_backup {
        StartupBannerAction::RestoreOrphanBackup
    } else {
        StartupBannerAction::Noop
    }
}

fn is_suppression_active(hkcu: &RegKey) -> bool {
    hkcu.open_subkey(BACKUP_PATH)
        .and_then(|key| key.get_value::<String, _>(ACTIVE_MARKER))
        .is_ok()
}

fn read_hide_banners_pref(hkcu: &RegKey) -> bool {
    hkcu.open_subkey(PREF_PATH)
        .and_then(|key| key.get_value::<u32, _>(PREF_VALUE_NAME))
        .ok()
        == Some(1)
}

fn write_hide_banners_pref(hkcu: &RegKey, enabled: bool) {
    if let Ok((key, _)) = hkcu.create_subkey(PREF_PATH) {
        let val = if enabled { 1u32 } else { 0u32 };
        let _ = key.set_value(PREF_VALUE_NAME, &val);
    }
}

pub fn restore_banners_on_exit() {
    let _guard = BANNER_REG_LOCK.lock().unwrap_or_else(|e| e.into_inner());
    let hkcu = RegKey::predef(HKEY_CURRENT_USER);
    if is_suppression_active(&hkcu) {
        restore_banners(&hkcu);
    }
}

pub fn check_and_recover_banners_on_startup() {
    let _guard = BANNER_REG_LOCK.lock().unwrap_or_else(|e| e.into_inner());
    let hkcu = RegKey::predef(HKEY_CURRENT_USER);
    match decide_startup_banner_action(read_hide_banners_pref(&hkcu), is_suppression_active(&hkcu)) {
        StartupBannerAction::Suppress => {
            let _ = suppress_banners(&hkcu);
        }
        StartupBannerAction::RestoreOrphanBackup => {
            restore_banners(&hkcu);
        }
        StartupBannerAction::Noop => {}
    }
}

#[tauri::command]
pub fn set_windows_banners_hidden(hidden: bool) -> Result<(), String> {
    let _guard = BANNER_REG_LOCK.lock().unwrap_or_else(|e| e.into_inner());
    let hkcu = RegKey::predef(HKEY_CURRENT_USER);
    if hidden {
        suppress_banners(&hkcu)?;
        write_hide_banners_pref(&hkcu, true);
        Ok(())
    } else {
        write_hide_banners_pref(&hkcu, false);
        restore_banners(&hkcu);
        Ok(())
    }
}

#[tauri::command]
pub fn get_windows_banners_hidden() -> bool {
    let hkcu = RegKey::predef(HKEY_CURRENT_USER);
    read_hide_banners_pref(&hkcu) || is_suppression_active(&hkcu)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn startup_banner_decision_respects_persisted_pref_and_orphan_backups() {
        assert_eq!(
            decide_startup_banner_action(true, false),
            StartupBannerAction::Suppress
        );
        assert_eq!(
            decide_startup_banner_action(true, true),
            StartupBannerAction::Suppress
        );
        assert_eq!(
            decide_startup_banner_action(false, true),
            StartupBannerAction::RestoreOrphanBackup
        );
        assert_eq!(
            decide_startup_banner_action(false, false),
            StartupBannerAction::Noop
        );
    }

    #[test]
    fn app_subkey_path_validation_allows_nested_win32_aumids_and_blocks_traversal() {
        assert!(is_valid_app_subkey_path("com.squirrel.Discord.Discord"));
        assert!(is_valid_app_subkey_path(
            "{1AC14E77-02E7-4E5D-B744-2EB1AE5198B7}\\WindowsPowerShell\\v1.0\\powershell.exe"
        ));
        assert!(!is_valid_app_subkey_path(""));
        assert!(!is_valid_app_subkey_path("\\leading"));
        assert!(!is_valid_app_subkey_path("trailing\\"));
        assert!(!is_valid_app_subkey_path("foo\\..\\bar"));
        assert!(!is_valid_app_subkey_path("foo\\\\bar"));
        assert!(!is_valid_app_subkey_path("bad\0id"));
    }
}
