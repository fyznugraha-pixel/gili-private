import React, { useMemo, useRef, useState } from "react";
import { ControlCenterPanel, FocusModeType } from "../../../../src/components/ui/ControlCenterPanel";
import { DropShelfPanel } from "../../../../src/components/ui/DropShelfPanel";
import { MediaExpandedPanel } from "../../../../src/components/ui/MediaExpandedPanel";
import { MiniNotePanel } from "../../../../src/components/ui/MiniNotePanel";
import { PomodoroPanel } from "../../../../src/components/ui/PomodoroPanel";
import { SystemMonitorPanel } from "../../../../src/components/ui/SystemMonitorPanel";
import { TodoListPanel } from "../../../../src/components/ui/TodoListPanel";
import { AudioSession, VolumeMixerPanel } from "../../../../src/components/ui/VolumeMixerPanel";
import { AiChatPanel } from "../../../../src/components/ui/aichat/AiChatPanel";
import { PrayerReminderPanel } from "../../../../src/components/ui/prayer/PrayerReminderPanel";
import { DropShelfTransferModal } from "../../../../src/components/ui/shelf/DropShelfTransferModal";
import { WaterReminderPanel } from "../../../../src/components/ui/water/WaterReminderPanel";
import type { MediaPayload } from "../../../../src/services/mediaLyricsStore";
import type { PomodoroMode } from "../../../../src/services/pomodoroService";
import type { TodoItem } from "../../../../src/services/todoUtils";
import type {
  ShelfTransferMode,
  ShelfTransferProgressPayload,
} from "../../../../src/types/shelfTransfer";
import {
  createDemoFocusModeOptions,
  DEMO_LYRICS_DATA,
  DEMO_POMODORO_SETTINGS,
  DEMO_POMODORO_STATS,
  DEMO_PRAYER_SCHEDULE,
  DEMO_SHELF_SESSION,
  DEMO_STASHED_FILES,
  DEMO_TODO_ITEMS,
} from "../../shims/giliDemoFixtures";
import { MOCK_AUDIO_SESSIONS } from "../../shims/tauriMockData";
import { GILI_ACCENTS } from "../../theme/tokens";
import { InteractiveClipboardPanel } from "./NotchAiAndToolsDrivers";
import { ensureQuickNoteBoardSeeded } from "./NotchInteractionDrivers";

export interface PomodoroStateOverride {
  mode: PomodoroMode;
  remainingSeconds: number;
  totalSeconds: number;
  isRunning: boolean;
  currentCycleSession: number;
}

export type ExpandedPanelTab =
  | "control_center"
  | "system_monitor"
  | "media_lyrics"
  | "drop_shelf"
  | "ai_chat"
  | "mini_note"
  | "todo_list"
  | "pomodoro"
  | "clipboard"
  | "prayer_reminder"
  | "water_reminder"
  | "volume_mixer";

export const HEADER_TITLES: Record<ExpandedPanelTab, string> = {
  control_center: "Pusat Kontrol",
  system_monitor: "Monitor Sistem",
  media_lyrics: "Media & Lirik",
  drop_shelf: "File Shelf",
  ai_chat: "AI Chat",
  mini_note: "Mini Note",
  todo_list: "To-Do List",
  pomodoro: "Pomodoro Timer",
  clipboard: "Clipboard History",
  prayer_reminder: "Jadwal Sholat",
  water_reminder: "Pengingat Minum",
  volume_mixer: "Volume Mixer",
};

export const PANEL_TABS = [
  "quick_control",
  "media_expanded",
  "drop_shelf",
  "sys_monitor",
  "ai_chat",
  "mini_note",
  "todo",
  "pomodoro",
  "clipboard",
  "prayer_reminder",
  "water_reminder",
  "volume_mixer",
];

export const PANEL_TAB_INDEX: Record<ExpandedPanelTab, number> = {
  control_center: 0,
  media_lyrics: 1,
  drop_shelf: 2,
  system_monitor: 3,
  ai_chat: 4,
  mini_note: 5,
  todo_list: 6,
  pomodoro: 7,
  clipboard: 8,
  prayer_reminder: 9,
  water_reminder: 10,
  volume_mixer: 11,
};

const noop = () => undefined;
const asyncNoop = async () => undefined;

interface NotchPanelBodiesProps {
  panel: ExpandedPanelTab;
  displayLevel: number;
  focusMode: FocusModeType;
  isHotspotOn: boolean;
  dynamicMedia: MediaPayload;
  elapsedSec: number;
  showLyrics: boolean;
  transferModalMode: ShelfTransferMode;
  transferProgress: Record<string, ShelfTransferProgressPayload>;
  todoItemsOverride?: TodoItem[];
  pomodoroState?: PomodoroStateOverride;
  clipboardSearchText: string;
}

export const NotchPanelBodies: React.FC<NotchPanelBodiesProps> = ({
  panel,
  displayLevel,
  focusMode,
  isHotspotOn,
  dynamicMedia,
  elapsedSec,
  showLyrics,
  transferModalMode,
  transferProgress,
  todoItemsOverride,
  pomodoroState,
  clipboardSearchText,
}) => {
  const volumeAdjustRef = useRef(false);
  const focusModeOptions = useMemo(() => createDemoFocusModeOptions(), []);
  const [audioSessions, setAudioSessions] = useState<AudioSession[]>(
    () => MOCK_AUDIO_SESSIONS,
  );
  const effectiveTodos = todoItemsOverride ?? DEMO_TODO_ITEMS;

  useMemo(() => {
    if (panel === "mini_note") {
      ensureQuickNoteBoardSeeded();
    }
  }, [panel]);

  return (
    <div className="relative w-full h-full min-w-0 overflow-hidden">
      {panel === "control_center" && (
        <ControlCenterPanel
          displayLevel={displayLevel}
          onSetDisplayLevel={noop}
          brightnessMode="manual"
          onSetBrightnessMode={noop}
          soundLevel={74}
          onSetSoundLevel={noop}
          wifiName="WiFi-Studio-5G"
          networkPing={14}
          btName="Studio Buds"
          isHotspotOn={isHotspotOn}
          onToggleHotspot={noop}
          focusMode={focusMode}
          onSelectFocusMode={noop}
          focusModeOptions={focusModeOptions}
          stashedFilesCount={DEMO_STASHED_FILES.length}
          onGoToTab={noop}
          onClose={noop}
        />
      )}

      {panel === "system_monitor" && (
        <SystemMonitorPanel ping={14} wifiSsid="WiFi-Studio-5G" />
      )}

      {panel === "media_lyrics" && (
        <MediaExpandedPanel
          slideDirection={0}
          media={dynamicMedia}
          isPlaying
          onMediaControl={noop}
          optAccent={GILI_ACCENTS.sapphire}
          showLyrics={showLyrics}
          onToggleLyrics={noop}
          lyricsData={DEMO_LYRICS_DATA}
          isLyricsLoading={false}
          mediaProgress={{ position: Math.round(elapsedSec), duration: 185 }}
          onSetMediaProgress={noop}
          isSeeking={false}
          onSetIsSeeking={noop}
          seekValue={Math.round(elapsedSec)}
          onSetSeekValue={noop}
          soundLevel={74}
          onSetSoundLevel={noop}
          isAdjustingVolumeRef={volumeAdjustRef}
        />
      )}

      {panel === "drop_shelf" && (
        <>
          <DropShelfPanel
            files={DEMO_STASHED_FILES}
            onRemoveFile={noop}
            onClearAll={noop}
            isDragOver={false}
          />
          {transferModalMode !== "idle" && (
            <DropShelfTransferModal
              mode={transferModalMode}
              session={DEMO_SHELF_SESSION}
              incomingProgress={transferProgress}
              activeDeviceName="HP Studio"
              onClose={noop}
              onCancel={noop}
            />
          )}
        </>
      )}

      {panel === "ai_chat" && (
        <AiChatPanel
          onPrevTab={noop}
          accentColor={GILI_ACCENTS.sapphire}
          optLanguage="id"
        />
      )}

      {panel === "mini_note" && (
        <MiniNotePanel optAccent={GILI_ACCENTS.sapphire} optLanguage="id" />
      )}

      {panel === "todo_list" && (
        <TodoListPanel
          items={effectiveTodos}
          optAccent={GILI_ACCENTS.sapphire}
          optLanguage="id"
          onAddItem={noop}
          onToggleItem={noop}
          onDeleteItem={noop}
        />
      )}

      {panel === "pomodoro" && (
        <PomodoroPanel
          mode={pomodoroState?.mode ?? "focus"}
          remainingSeconds={pomodoroState?.remainingSeconds ?? 1496}
          totalSeconds={pomodoroState?.totalSeconds ?? 1500}
          isRunning={pomodoroState?.isRunning ?? true}
          currentCycleSession={pomodoroState?.currentCycleSession ?? 2}
          settings={DEMO_POMODORO_SETTINGS}
          dailyStats={DEMO_POMODORO_STATS}
          todoItems={effectiveTodos}
          focusedTaskId={effectiveTodos[0]?.id ?? null}
          onSelectMode={noop}
          onToggleRun={noop}
          onResetSession={noop}
          onSkipSession={noop}
          onUpdateSettings={noop}
          onSelectFocusedTask={noop}
        />
      )}

      {panel === "clipboard" && (
        <InteractiveClipboardPanel searchText={clipboardSearchText} />
      )}

      {panel === "prayer_reminder" && (
        <PrayerReminderPanel
          schedule={DEMO_PRAYER_SCHEDULE}
          onRefreshSchedule={asyncNoop}
          onTriggerToast={noop}
          optLanguage="id"
          isLightMode={false}
          hasPrev
          hasNext
          onPrev={noop}
          onNext={noop}
        />
      )}

      {panel === "water_reminder" && (
        <WaterReminderPanel optLanguage="id" isLightMode={false} />
      )}

      {panel === "volume_mixer" && (
        <VolumeMixerPanel
          slideDirection={0}
          soundLevel={74}
          onSetSoundLevel={noop}
          audioSessions={audioSessions}
          onUpdateAudioSessions={setAudioSessions}
        />
      )}
    </div>
  );
};
