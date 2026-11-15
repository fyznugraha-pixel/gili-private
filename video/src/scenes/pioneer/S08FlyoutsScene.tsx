import React, { useMemo } from "react";
import { useCurrentFrame, useVideoConfig } from "remotion";
import { NavbarConfig } from "../../../../src/types/navbar";
import { GILI_ACCENTS } from "../../theme/tokens";
import { clampedInterpolate, giliSpring } from "../../theme/timing";
import { VideoLayoutMode, getLayoutPreset } from "../../theme/layoutPresets";
import { AnimatedCursor } from "../../components/base/AnimatedCursor";
import { FeatureBadge } from "../../components/base/FeatureBadge";
import { KineticHeadline } from "../../components/base/KineticHeadline";
import { LaptopViewportStage } from "../../components/base/LaptopViewportStage";
import { PioneerSplitLayout } from "../../components/base/PioneerSplitLayout";
import { GiliDockShowcase } from "../../components/gili/GiliDockShowcase";
import { GiliFlyoutsShowcase } from "../../components/gili/GiliFlyoutsShowcase";
import { GiliNotchShowcase } from "../../components/gili/GiliNotchShowcase";

type FlyoutName = React.ComponentProps<typeof GiliFlyoutsShowcase>["flyout"];

interface SceneProps {
  layout: VideoLayoutMode;
}

interface FlyoutStep {
  flyout: FlyoutName;
  label: string;
  anchorLeft?: number;
  anchorRight?: number;
  cursorX: number;
  panX: number;
}

const FLYOUT_STEPS: readonly FlyoutStep[] = [
  { flyout: "start", label: "START MENU", anchorLeft: 162, cursorX: 142, panX: 112 },
  { flyout: "search", label: "SEARCH GILI", anchorLeft: 200, cursorX: 178, panX: 98 },
  { flyout: "quickSettings", label: "QUICK SETTINGS", anchorRight: 245, cursorX: 656, panX: -92 },
  { flyout: "volume", label: "VOLUME MIXER", anchorRight: 215, cursorX: 684, panX: -102 },
  { flyout: "notificationsCalendar", label: "NOTIFIKASI & KALENDER", anchorRight: 108, cursorX: 812, panX: -116 },
  { flyout: "tray", label: "SYSTEM TRAY", anchorRight: 278, cursorX: 612, panX: -82 },
];

const STEP_FRAMES = 70;

export const S08FlyoutsScene: React.FC<SceneProps> = ({ layout }) => {
  const frame = useCurrentFrame();
  const { fps } = useVideoConfig();
  const preset = getLayoutPreset(layout);

  const stepIdx = Math.min(FLYOUT_STEPS.length - 1, Math.floor(frame / STEP_FRAMES));
  const step = FLYOUT_STEPS[stepIdx];
  const prevStep = FLYOUT_STEPS[Math.max(0, stepIdx - 1)];
  const localFrame = frame - stepIdx * STEP_FRAMES;

  const isExitLead = frame >= 390;
  const popScale = isExitLead
    ? clampedInterpolate(frame, [395, 415], [1, 0])
    : giliSpring(localFrame, fps, "snappy", 2);

  const peakZoom = layout === "9x16" ? 1.24 : 1.15;
  const camZoom = isExitLead
    ? clampedInterpolate(frame, [390, 420], [peakZoom, 1.0])
    : clampedInterpolate(frame, [0, 28], [1.12, peakZoom]);

  const smoothPanX = isExitLead
    ? clampedInterpolate(frame, [390, 420], [step.panX, 0])
    : clampedInterpolate(
        localFrame,
        [0, 22],
        [stepIdx === 0 ? 0 : prevStep.panX, step.panX]
      );

  const panY = isExitLead
    ? clampedInterpolate(frame, [390, 420], [layout === "9x16" ? -20 : -32, 0])
    : layout === "9x16"
    ? -20
    : -32;
  const cursorOpacity = clampedInterpolate(frame, [392, 412], [1, 0]);
  const wallpaperMix = clampedInterpolate(frame, [404, 420], [0, 0.25]);

  const flyoutDockConfig = useMemo<Partial<NavbarConfig>>(
    () => ({
      useGiliStart: true,
      useGiliSearch: true,
      useGiliQuickSettings: true,
      useGiliVolumeOutput: true,
      useGiliNotificationsCalendar: true,
      useGiliTray: true,
    }),
    []
  );

  const cursorKeyframes = useMemo(
    () =>
      FLYOUT_STEPS.map((item, idx) => ({
        frame: idx * STEP_FRAMES + 2,
        x: item.cursorX,
        y: 594,
        clickAtFrame: idx * STEP_FRAMES + 4,
      })),
    []
  );

  const groupIndex = stepIdx < 2 ? 0 : stepIdx < 4 ? 1 : 2;
  const groupDelay = groupIndex * 140;

  const headlineLines =
    groupIndex === 0
      ? ["Start & Search Gili,", "gantiin flyout bawaan Windows."]
      : groupIndex === 1
      ? ["Quick Settings & Mixer,", "kontrol output audio per app."]
      : ["Kalender & System Tray,", "senada semua dalam satu tema."];

  const subtitleText =
    groupIndex === 0
      ? "Semua panel sistem Windows kebuka dengan gaya gelap rapi langsung di atas Dock."
      : groupIndex === 1
      ? "Wi-Fi, Bluetooth, perangkat audio, dan slider volume tiap aplikasi kebaca live."
      : "Agenda, notifikasi, dan ikon tray ngumpul rapi tanpa gaya campur aduk.";

  const stageW = layout === "9x16" ? 1080 : 960;
  const stageH = layout === "9x16" ? 960 : 600;
  const baseScale = layout === "9x16" ? 0.96 : 0.82;

  const headerBlock = (
    <div className="flex flex-col gap-4">
      <FeatureBadge
        label={`6 JENDELA SISTEM // ${stepIdx + 1}/6: ${step.label}`}
        accentColor={GILI_ACCENTS.cyan}
        fontSize={preset.badgeSize}
      />
      <KineticHeadline
        key={`s08-group-${groupIndex}`}
        lines={headlineLines}
        subtitle={subtitleText}
        accentWord={groupIndex === 0 ? "flyout" : groupIndex === 1 ? "output" : "senada"}
        accentColor={GILI_ACCENTS.cyan}
        fontSize={layout === "9x16" ? 56 : 48}
        subtitleSize={preset.subheadlineSize}
        delayFrames={groupDelay}
      />
    </div>
  );

  const laptopStage = (
    <LaptopViewportStage
      width={stageW}
      height={stageH}
      baseScale={baseScale}
      zoom={camZoom}
      panX={smoothPanX}
      panY={panY}
      wallpaperMix={wallpaperMix}
      showMockWorkspace
      framed
      notchSlot={<GiliNotchShowcase panel="idle_media" theme="solid" scale={1} />}
      desktopContentSlot={
        popScale > 0.02 ? (
          <div
            key={step.flyout}
            style={{
              position: "absolute",
              bottom: step.flyout === "notificationsCalendar" ? 78 : 86,
              left: step.anchorLeft,
              right: step.anchorRight,
              transform: `translateY(${(1 - popScale) * 14}px) scale(${0.92 + popScale * 0.08})`,
              transformOrigin: step.anchorLeft !== undefined ? "bottom left" : "bottom right",
              opacity: Math.min(1, popScale * 1.15),
            }}
          >
            <GiliFlyoutsShowcase
              flyout={step.flyout}
              theme="solid"
              scale={step.flyout === "notificationsCalendar" ? 0.66 : 0.92}
              height={step.flyout === "notificationsCalendar" ? 640 : undefined}
            />
          </div>
        ) : undefined
      }
      dockSlot={
        <GiliDockShowcase
          variant="solidFloating"
          width={1080}
          scale={1}
          configOverride={flyoutDockConfig}
        />
      }
      dockBottomOffset={8}
      cursorSlot={
        cursorOpacity > 0.02 ? (
          <div style={{ position: "relative", width: "100%", height: "100%", opacity: cursorOpacity }}>
            <AnimatedCursor keyframes={cursorKeyframes} scale={1.3} />
          </div>
        ) : undefined
      }
    />
  );

  return <PioneerSplitLayout layout={layout} visual={laptopStage} copy={headerBlock} />;
};
