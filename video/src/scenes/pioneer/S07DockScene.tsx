import React, { useMemo } from "react";
import { useCurrentFrame } from "remotion";
import { DEFAULT_NAVBAR_MODULES } from "../../../../src/types/navbar";
import { GILI_ACCENTS } from "../../theme/tokens";
import { clampedInterpolate } from "../../theme/timing";
import { VideoLayoutMode, getLayoutPreset } from "../../theme/layoutPresets";
import { AnimatedCursor } from "../../components/base/AnimatedCursor";
import { FeatureBadge } from "../../components/base/FeatureBadge";
import { KineticHeadline } from "../../components/base/KineticHeadline";
import { LaptopViewportStage } from "../../components/base/LaptopViewportStage";
import { PioneerSplitLayout } from "../../components/base/PioneerSplitLayout";
import { GiliDockShowcase } from "../../components/gili/GiliDockShowcase";
import { GiliNotchShowcase } from "../../components/gili/GiliNotchShowcase";

interface PioneerSceneProps {
  layout: VideoLayoutMode;
}

export const S07DockScene: React.FC<PioneerSceneProps> = ({ layout }) => {
  const frame = useCurrentFrame();
  const preset = getLayoutPreset(layout);

  const isFloatingPhase = frame >= 85;
  const isCompactFloatDemo = frame >= 85 && frame < 135;
  const isLiquidPhase = frame >= 210 && frame < 404;
  const isFullSetupFinale = frame >= 310;

  const camZoom =
    frame < 185
      ? clampedInterpolate(frame, [0, 50, 185], [1.26, 1.48, 1.48])
      : frame < 378
      ? clampedInterpolate(frame, [185, 250, 378], [1.48, 1.0, 1.0])
      : clampedInterpolate(frame, [378, 420], [1.0, 1.1]);

  const camPanX =
    frame < 185
      ? clampedInterpolate(frame, [0, 55, 175], [0, 120, -150])
      : clampedInterpolate(frame, [185, 240], [-150, 0]);

  const panY9 =
    frame < 185
      ? clampedInterpolate(frame, [0, 50], [-115, -130])
      : frame < 378
      ? clampedInterpolate(frame, [185, 245], [-130, -58])
      : clampedInterpolate(frame, [378, 420], [-58, -6]);

  const panY16 =
    frame < 185
      ? clampedInterpolate(frame, [0, 50], [-80, -92])
      : frame < 378
      ? clampedInterpolate(frame, [185, 245], [-92, 0])
      : clampedInterpolate(frame, [378, 420], [0, -4]);

  const dockVariant = !isFloatingPhase
    ? "solidAnchored"
    : isLiquidPhase
    ? "liquidFloating"
    : "solidFloating";

  const dockConfigOverride = useMemo(
    () => (isCompactFloatDemo ? { modules: DEFAULT_NAVBAR_MODULES } : undefined),
    [isCompactFloatDemo]
  );

  const dockBottomOffset = isFloatingPhase ? 8 : 0;

  const cursorSlot = (
    <AnimatedCursor
      keyframes={[
        { frame: 0, x: 540, y: 540 },
        { frame: 85, x: 520, y: 590, clickAtFrame: 85 },
        { frame: 170, x: 760, y: 595, clickAtFrame: 170 },
        { frame: 260, x: 640, y: 592 },
        { frame: 360, x: 640, y: 440 },
        { frame: 416, x: 540, y: 580, clickAtFrame: 416 },
      ]}
      scale={1.3}
    />
  );

  const stageW = layout === "9x16" ? 1080 : 960;
  const stageH = layout === "9x16" ? 960 : 600;
  const baseScale = layout === "9x16" ? 0.96 : 0.82;
  const vibrantMix =
    clampedInterpolate(frame, [200, 240], [0, 1]) * clampedInterpolate(frame, [388, 418], [1, 0]);

  const headlineSubtitle = isFullSetupFinale
    ? "Notch hidup dan Taskbar Dock menyatu rapi buat workflow harian lo."
    : isLiquidPhase
    ? "Pilih Solid pekat yang tegas atau Liquid Glass bening dengan blur halus."
    : "Lengkap sama kapsul Pomodoro, CPU 28%, GPU 48C, sampai output audio.";

  const headerBlock = (
    <div className="flex flex-col gap-4">
      <FeatureBadge
        label="GILI TASKBAR DOCK // SOLID & LIQUID"
        accentColor={GILI_ACCENTS.emerald}
        fontSize={preset.badgeSize}
      />
      <KineticHeadline
        key={isFullSetupFinale ? "finale-title" : "dock-title"}
        lines={
          isFullSetupFinale
            ? ["Setup Windows lo,", "rapi, cepat, estetik."]
            : ["Mau nempel apa floating?", "Lebarnya auto ngepasin app lo."]
        }
        subtitle={headlineSubtitle}
        accentWord={isFullSetupFinale ? "estetik." : "auto"}
        accentColor={GILI_ACCENTS.emerald}
        fontSize={layout === "9x16" ? 56 : 48}
        subtitleSize={preset.subheadlineSize}
        delayFrames={isFullSetupFinale ? 310 : 0}
      />
    </div>
  );

  const laptopStage = (
    <LaptopViewportStage
      width={stageW}
      height={stageH}
      baseScale={baseScale}
      zoom={camZoom}
      panX={layout === "9x16" ? camPanX : camPanX * 0.7}
      panY={layout === "9x16" ? panY9 : panY16}
      wallpaperMix={vibrantMix}
      showMockWorkspace
      framed
      notchSlot={
        <GiliNotchShowcase
          panel="idle_media"
          theme={isLiquidPhase ? "liquid" : "solid"}
          scale={1}
        />
      }
      dockSlot={
        <GiliDockShowcase
          variant={dockVariant}
          width={1080}
          scale={1}
          configOverride={dockConfigOverride}
        />
      }
      dockBottomOffset={dockBottomOffset}
      cursorSlot={cursorSlot}
    />
  );

  const liquidMacroFade =
    clampedInterpolate(frame, [215, 245], [0, 1]) * clampedInterpolate(frame, [375, 402], [1, 0]);

  const liquidMacroBox =
    frame >= 210 && liquidMacroFade > 0.01 ? (
      <div
        style={{
          opacity: liquidMacroFade,
          ...(layout === "9x16"
            ? {
                position: "absolute" as const,
                bottom: 24,
                left: 0,
                right: 0,
              }
            : {}),
        }}
        className="flex flex-col items-center gap-2 pt-2 pointer-events-none"
      >
        <span className="text-[14px] font-semibold tracking-wider uppercase text-sky-300">
          {layout === "16x9"
            ? "Close-Up Liquid Glass Floating Dock"
            : "Zoom Liquid Glass Dock (Blur + Highlight)"}
        </span>
        <GiliDockShowcase
          variant="liquidFloating"
          width={layout === "16x9" ? 860 : 960}
          scale={layout === "16x9" ? 0.96 : 1.0}
        />
      </div>
    ) : null;

  const visualNode =
    layout === "16x9" ? (
      <div className="flex flex-col items-center gap-3 w-full">
        {laptopStage}
        {liquidMacroBox}
      </div>
    ) : (
      <div className="relative flex flex-col items-center w-full" style={{ height: 960 }}>
        {laptopStage}
        {liquidMacroBox}
      </div>
    );

  return <PioneerSplitLayout layout={layout} visual={visualNode} copy={headerBlock} />;
};
