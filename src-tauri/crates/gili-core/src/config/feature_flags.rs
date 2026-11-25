use serde::{Deserialize, Serialize};

/// Per-pillar runtime toggles allowing instant rollback to WebView2 fallback via JSON or env vars.
#[derive(Debug, Clone, PartialEq, Eq, Serialize, Deserialize)]
#[serde(default)]
pub struct NativeMigrationFlags {
    pub native_standby: bool,
    pub native_miniplayer: bool,
    pub native_taskbar: bool,
    pub native_flyouts: bool,
    pub native_notch: bool,
    pub native_settings: bool,
}

impl Default for NativeMigrationFlags {
    fn default() -> Self {
        Self {
            native_standby: true,
            native_miniplayer: true,
            native_taskbar: true,
            native_flyouts: true,
            native_notch: true,
            native_settings: true,
        }
    }
}

#[cfg(test)]
mod tests {
    use super::NativeMigrationFlags;

    #[test]
    fn default_enables_all_native_pillars_and_preserves_explicit_false_overrides() {
        let def = NativeMigrationFlags::default();
        assert!(def.native_standby);
        assert!(def.native_miniplayer);
        assert!(def.native_taskbar);
        assert!(def.native_flyouts);
        assert!(def.native_notch);
        assert!(def.native_settings);

        let partial: NativeMigrationFlags =
            serde_json::from_str(r#"{"native_notch": false, "native_settings": false}"#).unwrap();
        assert!(!partial.native_notch);
        assert!(!partial.native_settings);
        assert!(partial.native_taskbar);
        assert!(partial.native_flyouts);
        assert!(partial.native_miniplayer);
        assert!(partial.native_standby);
    }
}
