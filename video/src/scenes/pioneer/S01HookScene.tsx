import React from "react";
import { useCurrentFrame, useVideoConfig } from "remotion";
import { GILI_ACCENTS } from "../../theme/tokens";
import { clampedInterpolate, giliSpring } from "../../theme/timing";
import { VideoLayoutMode, getLayoutPreset } from "../../theme/layoutPresets";
import { AnimatedCursor } from "../../components/base/AnimatedCursor";
import { ClutteredDesktopOverlay } from "../../components/base/ClutteredDesktopOverlay";
import { FeatureBadge } from "../../components/base/FeatureBadge";
import { KineticHeadline } from "../../components/base/KineticHeadline";
import { LaptopViewportStage } from "../../components/base/LaptopViewportStage";
import { PioneerSplitLayout } from "../../components/base/PioneerSplitLayout";
import { GiliDockShowcase } from "../../components/gili/GiliDockShowcase";
import { GiliNotchShowcase } from "../../components/gili/GiliNotchShowcase";

interface PioneerSceneProps {
  layout: VideoLayoutMode;
}

export const S01HookScene: React.FC<PioneerSceneProps> = ({ layout }) => {
  const frame = useCurrentFrame();
  const { fps } = useVideoConfig();
  const preset = getLayoutPreset(layout);

  const isCleanPhase = frame >= 106;
  const beforeFadeOut = clampedInterpolate(frame, [94, 106], [1, 0]);
  const clutterOpacity = clampedInterpolate(frame, [104, 134], [1, 0]);
  const giliReveal = clampedInterpolate(frame, [114, 142], [0, 1]);
  const notchMorph = giliSpring(frame, fps, "snappy", 122);
  const camZoom = clampedInterpolate(frame, [0, 108, 170, 240], [0.96, 1.0, 1.04, 1.14]);
  const panY9 = clampedInterpolate(frame, [170, 240], [0, 24]);
  const panY16 = clampedInterpolate(frame, [170, 240], [0, 16]);
  const cursorOpacity = clampedInterpolate(frame, [196, 224], [0, 1]);

  const stageW = layout === "9x16" ? 1080 : 960;
  const stageH = layout === "9x16" ? 960 : 600;
  const baseScale = layout === "9x16" ? 0.96 : 0.82;

  const headerBlock = !isCleanPhase ? (
    <div key="hook-before" style={{ opacity: beforeFadeOut }} className="flex flex-col gap-4">
      <FeatureBadge label="WINDOWS SETUP CHECK" accentColor={GILI_ACCENTS.amber} fontSize={preset.badgeSize} />
      <KineticHeadline
        lines={["Desktop Windows lo", "masih berantakan gini?"]}
        subtitle="Window numpuk, taskbar kaku, layar kerjaan jadi gampang penuh."
        accentWord="berantakan"
        accentColor={GILI_ACCENTS.amber}
        fontSize={layout === "9x16" ? 60 : 52}
        subtitleSize={preset.subheadlineSize}
      />
    </div>
  ) : (
    <div key="hook-after" className="flex flex-col gap-4">
      <FeatureBadge
        label="GILI FOR WINDOWS"
        accentColor={GILI_ACCENTS.cyan}
        fontSize={preset.badgeSize}
        delayFrames={102}
      />
      <KineticHeadline
        lines={["Bikin jadi clean", "pake Gili."]}
        subtitle="Notch hidup di atas plus Dock rapi di bawah dalam satu ekosistem."
        accentWord="Gili."
        accentColor={GILI_ACCENTS.cyan}
        fontSize={layout === "9x16" ? 68 : 56}
        subtitleSize={preset.subheadlineSize}
        delayFrames={102}
      />
    </div>
  );

  const laptopStage = (
    <LaptopViewportStage
      width={stageW}
      height={stageH}
      baseScale={baseScale}
      zoom={camZoom}
      panY={layout === "9x16" ? panY9 : panY16}
      wallpaper="darkSapphire"
      showMockWorkspace
      framed
      desktopContentSlot={<ClutteredDesktopOverlay opacity={clutterOpacity} />}
      notchSlot={
        giliReveal > 0.02 ? (
          <div style={{ opacity: giliReveal }}>
            <GiliNotchShowcase
              panel={frame >= 122 ? "idle_media" : "idle_compact"}
              morphFromState={frame >= 122 ? "compact" : undefined}
              morphProgress={frame >= 122 ? notchMorph : 1}
              theme="solid"
              scale={1}
            />
          </div>
        ) : undefined
      }
      dockSlot={
        giliReveal > 0.02 ? (
          <div style={{ opacity: giliReveal, translate: `0 ${(1 - giliReveal) * 16}px` }}>
            <GiliDockShowcase variant="solidAnchored" width={1080} scale={1} />
          </div>
        ) : undefined
      }
      cursorSlot={
        cursorOpacity > 0.02 ? (
          <div style={{ position: "relative", width: "100%", height: "100%", opacity: cursorOpacity }}>
            <AnimatedCursor
              keyframes={[
                { frame: 196, x: 760, y: 310 },
                { frame: 240, x: 690, y: 245 },
              ]}
              scale={1.35}
            />
          </div>
        ) : undefined
      }
    />
  );

  return <PioneerSplitLayout layout={layout} visual={laptopStage} copy={headerBlock} />;
};
