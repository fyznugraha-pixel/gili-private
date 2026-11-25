pub mod ai_chat;
pub mod clipboard;
pub mod control_center;
pub mod icons_media;
pub mod media;
pub mod mini_note;
pub mod notif_center;
pub mod pomodoro;
pub mod prayer;
pub mod shelf;
pub mod sys_monitor;
pub mod todo;
pub mod volume_mixer;
pub mod water;

pub use ai_chat::{paint_ai_chat_tab, AiChatTabState};
pub use clipboard::{paint_clipboard_tab, ClipboardEntry, ClipboardTabState};
pub use control_center::{paint_control_center_tab, BrightnessMode, ControlCenterTabState};
pub use media::{paint_media_tab, LyricLine, MediaTabState, QueueHistoryItem};
pub use mini_note::{paint_mini_note_tab, MiniNoteCardItem, MiniNoteTabState};
pub use notif_center::{
    paint_notif_center_tab, NotifAppStat, NotifCenterCard, NotifCenterTabState,
};
pub use pomodoro::{paint_pomodoro_tab, PomodoroMode, PomodoroTabState};
pub use prayer::{paint_prayer_tab, PrayerRowItem, PrayerTabState};
pub use shelf::{paint_shelf_tab, ShelfFileCard, ShelfFileKind, ShelfTabState};
pub use sys_monitor::{paint_sys_monitor_tab, SysMonitorTabState};
pub use todo::{paint_todo_tab, TodoDueStatus, TodoFilter, TodoTabState, TodoTaskRow};
pub use volume_mixer::{paint_volume_mixer_tab, AudioAppSession, VolumeMixerTabState};
pub use water::{paint_water_tab, WaterHourSlot, WaterTabState};

use crate::model::{ExpandedTabId, NotchHitMap};
use gili_native_gfx::canvas::GfxCanvas;
use gili_native_gfx::geometry::RectF;

#[derive(Debug, Clone, Default)]
pub struct ExpandedTabsState {
    pub media: MediaTabState,
    pub control_center: ControlCenterTabState,
    pub volume_mixer: VolumeMixerTabState,
    pub todo: TodoTabState,
    pub mini_note: MiniNoteTabState,
    pub pomodoro: PomodoroTabState,
    pub sys_monitor: SysMonitorTabState,
    pub water: WaterTabState,
    pub prayer: PrayerTabState,
    pub shelf: ShelfTabState,
    pub clipboard: ClipboardTabState,
    pub notif_center: NotifCenterTabState,
    pub ai_chat: AiChatTabState,
}

/// Renders the active expanded tab body inside the `content_rect` returned by `paint_panel_frame`.
pub fn paint_expanded_tab(
    canvas: &mut GfxCanvas<'_>,
    content_rect: RectF,
    active_tab: ExpandedTabId,
    tabs_state: &ExpandedTabsState,
    is_light: bool,
    hit_map: &mut NotchHitMap,
) {
    match active_tab {
        ExpandedTabId::MediaExpanded => {
            paint_media_tab(canvas, content_rect, &tabs_state.media, is_light, hit_map);
        }
        ExpandedTabId::QuickControl => {
            paint_control_center_tab(canvas, content_rect, &tabs_state.control_center, is_light, hit_map);
        }
        ExpandedTabId::VolumeMixer => {
            paint_volume_mixer_tab(canvas, content_rect, &tabs_state.volume_mixer, is_light, hit_map);
        }
        ExpandedTabId::Todo => {
            paint_todo_tab(canvas, content_rect, &tabs_state.todo, is_light, hit_map);
        }
        ExpandedTabId::MiniNote => {
            paint_mini_note_tab(canvas, content_rect, &tabs_state.mini_note, is_light, hit_map);
        }
        ExpandedTabId::Pomodoro => {
            paint_pomodoro_tab(canvas, content_rect, &tabs_state.pomodoro, is_light, hit_map);
        }
        ExpandedTabId::SysMonitor => {
            paint_sys_monitor_tab(canvas, content_rect, &tabs_state.sys_monitor, is_light, hit_map);
        }
        ExpandedTabId::WaterReminder => {
            paint_water_tab(canvas, content_rect, &tabs_state.water, is_light, hit_map);
        }
        ExpandedTabId::PrayerReminder => {
            paint_prayer_tab(canvas, content_rect, &tabs_state.prayer, is_light, hit_map);
        }
        ExpandedTabId::DropShelf => {
            paint_shelf_tab(canvas, content_rect, &tabs_state.shelf, is_light, hit_map);
        }
        ExpandedTabId::Clipboard => {
            paint_clipboard_tab(canvas, content_rect, &tabs_state.clipboard, is_light, hit_map);
        }
        ExpandedTabId::NotifCenter => {
            paint_notif_center_tab(canvas, content_rect, &tabs_state.notif_center, is_light, hit_map);
        }
        ExpandedTabId::AiChat => {
            paint_ai_chat_tab(canvas, content_rect, &tabs_state.ai_chat, is_light, hit_map);
        }
        _ => {}
    }
}
