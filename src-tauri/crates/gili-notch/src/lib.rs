pub mod host;
pub mod hud;
pub mod icons;
pub mod idle;
pub mod model;
pub mod panel_frame;
pub mod renderer;
pub mod surface;
pub mod tabs;

pub use gili_native_gfx::notch_geometry::NotchPosition;
pub use host::{NativeNotchAction, NativeNotchHost, NotchController, NotchPlacement, NotchTriggerMode};

pub use model::{
    BatteryInfo, DecodedBitmap, ExpandedTabId, FocusMode, IdleLayoutConfig, IdleRuntimeState,
    IdleSize, IdleSlotItem, MediaIdleState, NotchFontSize, NotchHitAction, NotchHitEntry,
    NotchHitMap, NotchRenderOutput, NotchShape, NotchState, NotchSurfaceConfig, NotchThemeMode,
    NotchVariant, NotifHudKind, NotifHudState, PanelFrameState, WeatherInfo,
};
pub use renderer::{compute_body_rect, paint_notch};
pub use surface::{compute_notch_radii, paint_notch_surface, NotchRadii};
pub use tabs::{
    paint_expanded_tab, AiChatTabState, AudioAppSession, BrightnessMode, ClipboardEntry,
    ClipboardTabState, ControlCenterTabState, ExpandedTabsState, LyricLine, MediaTabState,
    MiniNoteCardItem, MiniNoteTabState, NotifAppStat, NotifCenterCard, NotifCenterTabState,
    PomodoroMode, PomodoroTabState, PrayerRowItem, PrayerTabState, QueueHistoryItem,
    ShelfFileCard, ShelfFileKind, ShelfTabState, SysMonitorTabState, TodoDueStatus, TodoFilter,
    TodoTabState, TodoTaskRow, VolumeMixerTabState, WaterHourSlot, WaterTabState,
};
