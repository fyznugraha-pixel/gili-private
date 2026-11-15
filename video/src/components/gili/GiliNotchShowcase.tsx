import React, { useMemo, useRef } from "react";
import { Img, staticFile, useCurrentFrame, useVideoConfig } from "remotion";
import { PanelFrame } from "../../../../src/components/ui/PanelNavHeader";
import { ControlCenterPanel, FocusModeType } from "../../../../src/components/ui/ControlCenterPanel";
import { SystemMonitorPanel } from "../../../../src/components/ui/SystemMonitorPanel";
import { MediaExpandedPanel } from "../../../../src/components/ui/MediaExpandedPanel";
import { DropShelfPanel } from "../../../../src/components/ui/DropShelfPanel";
import { DropShelfTransferModal } from "../../../../src/components/ui/shelf/DropShelfTransferModal";
import { QuickAiChatNotchCard } from "../../../../src/components/ui/aichat/QuickAiChatNotchCard";
import { QuickTodoNotchCard } from "../../../../src/components/ui/QuickTodoNotchCard";
import { WaterNotchToast } from "../../../../src/components/ui/water/WaterNotchToast";
import type { TodoItem } from "../../../../src/services/todoUtils";
import type {
  ShelfTransferMode,
  ShelfTransferProgressPayload,
} from "../../../../src/types/shelfTransfer";
import {
  createDemoFocusModeOptions,
  DEMO_BATTERY,
  DEMO_FIXED_DATE,
  DEMO_LYRICS_DATA,
  DEMO_MEDIA_PAYLOAD,
  DEMO_SHELF_SESSION,
  DEMO_STASHED_FILES,
  DEMO_TODO_ITEMS,
  DEMO_WATER_DATA,
  DEMO_WEATHER,
} from "../../shims/giliDemoFixtures";
import { GILI_ACCENTS, GiliThemeMode } from "../../theme/tokens";
import { clampedInterpolate } from "../../theme/timing";
import { GiliNotchShell, NotchVisualState } from "./GiliNotchShell";
import { useGiliDelayRender } from "./GiliNativeHost";

export type NotchPanelTab =
  | "idle_compact"
  | "idle_media"
  | "hover_media"
  | "control_center"
  | "system_monitor"
  | "media_lyrics"
  | "drop_shelf"
  | "quick_todo"
  | "quick_ai"
  | "water_toast";

interface GiliNotchShowcaseProps {
  panel: NotchPanelTab;
  morphFromState?: NotchVisualState;
  morphProgress?: number;
  theme?: GiliThemeMode;
  isIsland?: boolean;
  scale?: number;
  showLyrics?: boolean;
  focusMode?: FocusModeType;
  isHotspotOn?: boolean;
  mediaSecondsOffset?: number;
  transferModalMode?: ShelfTransferMode;
  transferProgress?: Record<string, ShelfTransferProgressPayload>;
  todoItemsOverride?: TodoItem[];
  displayLevelOverride?: number;
}

const noop = () => undefined;

const HEADER_TITLES: Partial<Record<NotchPanelTab, string>> = {
  control_center: "Pusat Kontrol",
  system_monitor: "Monitor Sistem",
  media_lyrics: "Media & Lirik",
  drop_shelf: "File Shelf",
};

const PANEL_TABS = ["quick_control", "media_expanded", "drop_shelf", "sys_monitor"];

const PANEL_TAB_INDEX: Partial<Record<NotchPanelTab, number>> = {
  control_center: 0,
  media_lyrics: 1,
  drop_shelf: 2,
  system_monitor: 3,
};

const EQUALIZER_BARS = [0.42, 0.85, 0.64, 0.94, 0.52];

export const GiliNotchShowcase: React.FC<GiliNotchShowcaseProps> = ({
  panel,
  morphFromState,
  morphProgress = 1,
  theme = "solid",
  isIsland = false,
  scale = 1,
  showLyrics = true,
  focusMode = "Normal",
  isHotspotOn = false,
  mediaSecondsOffset = 0,
  transferModalMode = "idle",
  transferProgress = {},
  todoItemsOverride,
  displayLevelOverride,
}) => {
  useGiliDelayRender(
    transferModalMode !== "idle" ? "Notch-QRTransfer" : "Notch-Panel",
    transferModalMode !== "idle" ? 130 : 40
  );
  const frame = useCurrentFrame();
  const { fps } = useVideoConfig();
  const volumeAdjustRef = useRef(false);
  const focusModeOptions = useMemo(() => createDemoFocusModeOptions(), []);

  const visualState: NotchVisualState =
    panel === "idle_compact"
      ? "compact"
      : panel === "idle_media"
      ? "idle"
      : panel === "hover_media"
      ? "hover"
      : panel === "quick_todo"
      ? "quick_todo"
      : panel === "quick_ai"
      ? "quick_ai"
      : panel === "water_toast"
      ? "water_toast"
      : "expanded";

  const elapsedSec = Math.min(180, 42 + mediaSecondsOffset + frame / fps);
  const dynamicMedia = useMemo(
    () => ({
      ...DEMO_MEDIA_PAYLOAD,
      position: Math.round(elapsedSec),
    }),
    [elapsedSec]
  );

  const ambientUrl =
    panel === "idle_media" || panel === "hover_media" || panel === "media_lyrics"
      ? DEMO_MEDIA_PAYLOAD.thumbnail || null
      : null;

  const isExpandedPanel = visualState === "expanded";
  const panelTitle = HEADER_TITLES[panel];

  return (
    <GiliNotchShell
      visualState={visualState}
      morphFromState={morphFromState}
      morphProgress={morphProgress}
      theme={theme}
      isIsland={isIsland}
      ambientImageUrl={ambientUrl}
      surfaceTone={panel === "drop_shelf" && frame % 120 > 85 ? "drag_over" : "default"}
      scale={scale}
    >
      {panel === "idle_media" && (
        <div className="w-full h-full px-3 flex items-center justify-between gap-2.5">
          <div className="flex items-center gap-2 min-w-0">
            <Img
              src={DEMO_MEDIA_PAYLOAD.thumbnail || staticFile("gili-icons/gili-icon-small.svg")}
              alt=""
              className="w-4 h-4 rounded-[4px] shrink-0 object-cover"
            />
            <span className="text-[11px] font-medium text-white/90 truncate max-w-[130px]">
              {DEMO_MEDIA_PAYLOAD.title}
            </span>
          </div>
          <div className="flex items-end gap-[2.5px] h-3 shrink-0 pr-0.5">
            {EQUALIZER_BARS.map((base, idx) => {
              const wave =
                0.35 +
                0.65 *
                  Math.abs(
                    Math.sin((frame / fps) * 4.5 + idx * 1.15)
                  ) *
                  base;
              return (
                <span
                  key={idx}
                  style={{
                    width: 2.5,
                    height: `${Math.round(wave * 12)}px`,
                    borderRadius: 9999,
                    backgroundColor: GILI_ACCENTS.sapphire,
                  }}
                />
              );
            })}
          </div>
        </div>
      )}

      {panel === "hover_media" && (
        <div className="w-full h-full px-3.5 flex items-center justify-between gap-3">
          <div className="flex items-center gap-2.5 min-w-0">
            <Img
              src={DEMO_MEDIA_PAYLOAD.thumbnail || staticFile("gili-icons/gili-icon-small.svg")}
              alt=""
              className="w-6 h-6 rounded-[6px] shrink-0 object-cover"
            />
            <div className="flex flex-col min-w-0 leading-tight">
              <span className="text-[11px] font-semibold text-white truncate">
                {DEMO_MEDIA_PAYLOAD.title}
              </span>
              <span className="text-[9.5px] text-white/60 truncate">
                {DEMO_MEDIA_PAYLOAD.artist}
              </span>
            </div>
          </div>
          <span className="text-[10px] font-medium text-sky-300/90 tabular-nums shrink-0">
            19:30
          </span>
        </div>
      )}

      {isExpandedPanel && panelTitle && (
        <PanelFrame
          title={panelTitle}
          battery={DEMO_BATTERY}
          time={DEMO_FIXED_DATE}
          weather={DEMO_WEATHER}
          hasPrev
          hasNext
          onPrev={noop}
          onNext={noop}
          totalPages={PANEL_TABS.length}
          currentPageIndex={PANEL_TAB_INDEX[panel] ?? 0}
          tabs={PANEL_TABS}
          optLanguage="id"
          isMusicPage={panel === "media_lyrics"}
          themeMode={theme === "liquid" ? "glass" : "solid"}
        >
          <div className="relative w-full h-full min-w-0 overflow-hidden">
            {panel === "control_center" && (
              <ControlCenterPanel
                displayLevel={displayLevelOverride ?? clampedInterpolate(frame, [0, 90], [72, 86])}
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
          </div>
        </PanelFrame>
      )}

      {panel === "quick_todo" && (
        <QuickTodoNotchCard
          todoItems={todoItemsOverride ?? DEMO_TODO_ITEMS}
          optAccent={GILI_ACCENTS.sapphire}
          optLanguage="id"
          shortcutLabel="Alt + T"
          isIsland={isIsland}
          onSave={noop}
          onToggleTodo={noop}
          onDeleteTodo={noop}
          onCancel={noop}
          onOpenTodoList={noop}
        />
      )}

      {panel === "quick_ai" && (
        <QuickAiChatNotchCard
          isIsland={isIsland}
          shortcutLabel="Ctrl + Alt + A"
          optLanguage="id"
          onOpenFullChat={noop}
          onCancel={noop}
        />
      )}

      {panel === "water_toast" && (
        <div className="w-full h-full flex items-center">
          <WaterNotchToast
            type="time_to_drink"
            data={DEMO_WATER_DATA}
            isLightMode={false}
            loggedAmount={250}
            onDrinkQuick={noop}
            onSnooze={noop}
            onUndo={noop}
            onFreeze={noop}
            onViewWaterTab={noop}
            onDismiss={noop}
          />
        </div>
      )}
    </GiliNotchShell>
  );
};
