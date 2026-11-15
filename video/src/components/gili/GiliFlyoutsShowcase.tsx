import React from "react";
import { StartMenuView } from "../../../../src/components/taskbarFlyout/views/StartMenuView";
import { SearchView } from "../../../../src/components/taskbarFlyout/views/SearchView";
import { TrayFlyoutView } from "../../../../src/components/taskbarFlyout/views/TrayFlyoutView";
import { QuickSettingsView } from "../../../../src/components/taskbarFlyout/views/QuickSettingsView";
import { SoundOutputMixerView } from "../../../../src/components/taskbarFlyout/views/SoundOutputMixerView";
import { NotificationsCalendarView } from "../../../../src/components/taskbarFlyout/views/NotificationsCalendarView";
import { FrostedGlassOverlay } from "../../../../src/components/ui/FrostedGlassOverlay";
import { computeCalibratedGlassPalette } from "../../../../src/utils/frostedGlass";
import { GiliThemeMode, GILI_SURFACE_MODES } from "../../theme/tokens";
import { useGiliDelayRender } from "./GiliNativeHost";

export type GiliFlyoutKind =
  | "start"
  | "search"
  | "tray"
  | "quickSettings"
  | "volume"
  | "notificationsCalendar";

interface GiliFlyoutsShowcaseProps {
  flyout: GiliFlyoutKind;
  theme?: GiliThemeMode;
  isLightMode?: boolean;
  scale?: number;
  width?: number;
  height?: number;
}

const DEFAULT_SIZES: Record<GiliFlyoutKind, { w: number; h: number }> = {
  start: { w: 460, h: 420 },
  search: { w: 460, h: 420 },
  tray: { w: 320, h: 250 },
  quickSettings: { w: 390, h: 430 },
  volume: { w: 380, h: 410 },
  notificationsCalendar: { w: 390, h: 460 },
};

const noop = () => undefined;

export const GiliFlyoutsShowcase: React.FC<GiliFlyoutsShowcaseProps> = ({
  flyout,
  theme = "solid",
  isLightMode = false,
  scale = 1,
  width,
  height,
}) => {
  useGiliDelayRender(`GiliFlyout-${flyout}-${theme}`, 70);
  const dims = DEFAULT_SIZES[flyout];
  const boxW = width ?? dims.w;
  const boxH = height ?? dims.h;
  const isLiquid = theme === "liquid";
  const surfaceMode = GILI_SURFACE_MODES[theme];

  return (
    <div
      data-taskbar-theme={theme}
      data-taskbar-light={isLightMode ? "true" : "false"}
      style={{
        width: boxW,
        height: boxH,
        transform: `scale(${scale})`,
        transformOrigin: "center center",
      }}
      className="select-none"
    >
      <div
        role="dialog"
        aria-label={`Gili Flyout ${flyout}`}
        className="gili-flyout-container w-full h-full flex flex-col relative p-3.5 box-border overflow-hidden"
        style={{
          backdropFilter: isLiquid ? surfaceMode.backdropFilter : "none",
          WebkitBackdropFilter: isLiquid ? surfaceMode.backdropFilter : "none",
          boxShadow: surfaceMode.boxShadow,
        }}
      >
        {isLiquid && (
          <FrostedGlassOverlay
            palette={computeCalibratedGlassPalette({
              opacity: 0.78,
              blur: 68,
              isLight: isLightMode,
            })}
            isLight={isLightMode}
            borderRadius="inherit"
            showBevelBorder={false}
          />
        )}

        <div className="relative z-10 w-full h-full flex flex-col overflow-hidden">
          {flyout === "start" && (
            <StartMenuView onClose={noop} onOpenSearch={noop} />
          )}
          {flyout === "search" && (
            <SearchView
              onClose={noop}
              initialTab="all"
              initialQuery=""
              onConsumeInitialQuery={noop}
            />
          )}
          {flyout === "tray" && <TrayFlyoutView onClose={noop} />}
          {flyout === "quickSettings" && (
            <QuickSettingsView
              onClose={noop}
              onSwitchToVolumeMixer={noop}
            />
          )}
          {flyout === "volume" && (
            <SoundOutputMixerView onClose={noop} onBack={noop} />
          )}
          {flyout === "notificationsCalendar" && (
            <NotificationsCalendarView onClose={noop} />
          )}
        </div>
      </div>
    </div>
  );
};
