import React, { useMemo, useState } from "react";
import { Img, staticFile, useCurrentFrame, useVideoConfig } from "remotion";
import type { FocusModeType } from "../../../../src/components/ui/ControlCenterPanel";
import { PanelFrame } from "../../../../src/components/ui/PanelNavHeader";
import { QuickAiChatNotchCard } from "../../../../src/components/ui/aichat/QuickAiChatNotchCard";
import { QuickTodoNotchCard } from "../../../../src/components/ui/QuickTodoNotchCard";
import { WaterNotchToast } from "../../../../src/components/ui/water/WaterNotchToast";
import type { TodoItem } from "../../../../src/services/todoUtils";
import type {
  ShelfTransferMode,
  ShelfTransferProgressPayload,
} from "../../../../src/types/shelfTransfer";
import {
  DEMO_BATTERY,
  DEMO_FIXED_DATE,
  DEMO_MEDIA_PAYLOAD,
  DEMO_TODO_ITEMS,
  DEMO_WATER_DATA,
  DEMO_WEATHER,
} from "../../shims/giliDemoFixtures";
import { clampedInterpolate } from "../../theme/timing";
import { GILI_ACCENTS, GiliThemeMode } from "../../theme/tokens";
import { useGiliDelayRender } from "./GiliNativeHost";
import { GiliNotchShell, NotchVisualState } from "./GiliNotchShell";
import { InteractiveQuickAiCard, QuickAiInteractionState } from "./NotchAiAndToolsDrivers";
import {
  InteractiveQuickNoteCard,
  InteractiveQuickTodoCard,
  QuickNoteInteractionState,
  QuickTodoInteractionState,
} from "./NotchInteractionDrivers";
import {
  ExpandedPanelTab,
  HEADER_TITLES,
  NotchPanelBodies,
  PANEL_TABS,
  PANEL_TAB_INDEX,
  PomodoroStateOverride,
} from "./NotchPanelBodies";

export type NotchPanelTab =
  | "idle_compact"
  | "idle_media"
  | "hover_media"
  | "quick_todo"
  | "quick_note"
  | "quick_ai"
  | "water_toast"
  | ExpandedPanelTab;

export interface GiliNotchShowcaseProps {
  panel: NotchPanelTab;
  morphFromState?: NotchVisualState;
  morphProgress?: number;
  theme?: GiliThemeMode;
  isIsland?: boolean;
  liquidBlurOverride?: number;
  scale?: number;
  widthOverride?: number;
  heightOverride?: number;
  showLyrics?: boolean;
  focusMode?: FocusModeType;
  isHotspotOn?: boolean;
  mediaSecondsOffset?: number;
  transferModalMode?: ShelfTransferMode;
  transferProgress?: Record<string, ShelfTransferProgressPayload>;
  todoItemsOverride?: TodoItem[];
  displayLevelOverride?: number;
  quickTodoInteraction?: QuickTodoInteractionState;
  quickNoteInteraction?: QuickNoteInteractionState;
  quickAiInteraction?: QuickAiInteractionState;
  clipboardSearchText?: string;
  pomodoroState?: PomodoroStateOverride;
}

const noop = () => undefined;
const EQUALIZER_BARS = [0.42, 0.85, 0.64, 0.94, 0.52];

function isExpandedPanelTab(panel: NotchPanelTab): panel is ExpandedPanelTab {
  return (
    panel !== "idle_compact" &&
    panel !== "idle_media" &&
    panel !== "hover_media" &&
    panel !== "quick_todo" &&
    panel !== "quick_note" &&
    panel !== "quick_ai" &&
    panel !== "water_toast"
  );
}

export const GiliNotchShowcase: React.FC<GiliNotchShowcaseProps> = ({
  panel,
  morphFromState,
  morphProgress = 1,
  theme = "solid",
  isIsland = false,
  liquidBlurOverride,
  scale = 1,
  widthOverride,
  heightOverride,
  showLyrics = true,
  focusMode = "Normal",
  isHotspotOn = false,
  mediaSecondsOffset = 0,
  transferModalMode = "idle",
  transferProgress = {},
  todoItemsOverride,
  displayLevelOverride,
  quickTodoInteraction,
  quickNoteInteraction,
  quickAiInteraction,
  clipboardSearchText = "",
  pomodoroState,
}) => {
  useGiliDelayRender(
    transferModalMode !== "idle" ? "Notch-QRTransfer" : "Notch-Panel",
    transferModalMode !== "idle" ? 130 : 40,
  );
  const frame = useCurrentFrame();
  const { fps } = useVideoConfig();
  const [dynamicHeightEntry, setDynamicHeightEntry] = useState<{
    panel: NotchPanelTab;
    height: number;
  } | null>(null);

  const handleDynamicHeightChange = React.useCallback(
    (height: number) => {
      setDynamicHeightEntry({ panel, height });
    },
    [panel],
  );
  const dynamicCardHeight =
    dynamicHeightEntry?.panel === panel ? dynamicHeightEntry.height : null;

  const visualState: NotchVisualState =
    panel === "idle_compact"
      ? "compact"
      : panel === "idle_media"
      ? "idle"
      : panel === "hover_media"
      ? "hover"
      : panel === "quick_todo"
      ? "quick_todo"
      : panel === "quick_note"
      ? "quick_note"
      : panel === "quick_ai"
      ? "quick_ai"
      : panel === "water_toast"
      ? "water_toast"
      : panel === "ai_chat"
      ? "ai_chat"
      : "expanded";

  const resolvedDynamicHeight =
    heightOverride ??
    (panel === "quick_todo" && quickTodoInteraction
      ? (dynamicCardHeight ?? 204)
      : panel === "quick_note" && quickNoteInteraction
      ? (dynamicCardHeight ?? 156)
      : panel === "quick_ai" && quickAiInteraction
      ? (dynamicCardHeight ?? 138)
      : undefined);

  const elapsedSec = Math.min(180, 42 + mediaSecondsOffset + frame / fps);
  const dynamicMedia = useMemo(
    () => ({
      ...DEMO_MEDIA_PAYLOAD,
      position: Math.round(elapsedSec),
    }),
    [elapsedSec],
  );

  const ambientUrl =
    panel === "idle_media" || panel === "hover_media" || panel === "media_lyrics"
      ? DEMO_MEDIA_PAYLOAD.thumbnail || null
      : null;

  const isExpandedPanel = isExpandedPanelTab(panel);
  const displayLevel =
    displayLevelOverride ?? clampedInterpolate(frame, [0, 90], [72, 86]);

  return (
    <GiliNotchShell
      visualState={visualState}
      morphFromState={morphFromState}
      morphProgress={morphProgress}
      theme={theme}
      isIsland={isIsland}
      liquidBlurOverride={liquidBlurOverride}
      ambientImageUrl={ambientUrl}
      surfaceTone={panel === "drop_shelf" && frame % 120 > 85 ? "drag_over" : "default"}
      scale={scale}
      widthOverride={widthOverride}
      heightOverride={resolvedDynamicHeight}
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
                0.65 * Math.abs(Math.sin((frame / fps) * 4.5 + idx * 1.15)) * base;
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

      {isExpandedPanel && (
        <PanelFrame
          title={HEADER_TITLES[panel]}
          battery={DEMO_BATTERY}
          time={DEMO_FIXED_DATE}
          weather={DEMO_WEATHER}
          hasPrev
          hasNext
          onPrev={noop}
          onNext={noop}
          hideTitleBar={panel === "ai_chat" || panel === "prayer_reminder"}
          totalPages={PANEL_TABS.length}
          currentPageIndex={PANEL_TAB_INDEX[panel]}
          tabs={PANEL_TABS}
          optLanguage="id"
          isMusicPage={panel === "media_lyrics"}
          themeMode={theme === "liquid" ? "glass" : "solid"}
        >
          <NotchPanelBodies
            panel={panel}
            displayLevel={displayLevel}
            focusMode={focusMode}
            isHotspotOn={isHotspotOn}
            dynamicMedia={dynamicMedia}
            elapsedSec={elapsedSec}
            showLyrics={showLyrics}
            transferModalMode={transferModalMode}
            transferProgress={transferProgress}
            todoItemsOverride={todoItemsOverride}
            pomodoroState={pomodoroState}
            clipboardSearchText={clipboardSearchText}
          />
        </PanelFrame>
      )}

      {panel === "quick_todo" &&
        (quickTodoInteraction ? (
          <InteractiveQuickTodoCard
            interaction={quickTodoInteraction}
            baseItems={todoItemsOverride ?? DEMO_TODO_ITEMS}
            isIsland={isIsland}
            onHeightChange={handleDynamicHeightChange}
          />
        ) : (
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
        ))}

      {panel === "quick_note" &&
        (quickNoteInteraction ? (
          <InteractiveQuickNoteCard
            interaction={quickNoteInteraction}
            isIsland={isIsland}
            onHeightChange={handleDynamicHeightChange}
          />
        ) : null)}

      {panel === "quick_ai" &&
        (quickAiInteraction ? (
          <InteractiveQuickAiCard
            interaction={quickAiInteraction}
            isIsland={isIsland}
            onHeightChange={handleDynamicHeightChange}
          />
        ) : (
          <QuickAiChatNotchCard
            isIsland={isIsland}
            shortcutLabel="Ctrl + Alt + A"
            optLanguage="id"
            onOpenFullChat={noop}
            onCancel={noop}
          />
        ))}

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
