import React from "react";
import { useCurrentFrame, useVideoConfig } from "remotion";
import { GILI_ACCENTS } from "../../theme/tokens";
import { clampedInterpolate, giliSpring } from "../../theme/timing";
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

export const S02NotchScene: React.FC<PioneerSceneProps> = ({ layout }) => {
  const frame = useCurrentFrame();
  const { fps } = useVideoConfig();
  const preset = getLayoutPreset(layout);

  const hoverSpring = giliSpring(frame, fps, "snappy", 22);
  const expandSpring = giliSpring(frame, fps, "smooth", 64);

  const inHoverPhase = frame >= 22 && frame < 64;
  const inExpandedPhase = frame >= 64;

  const panel = inExpandedPhase ? "control_center" : inHoverPhase ? "hover_media" : "idle_media";
  const morphFrom = inExpandedPhase ? "hover" : inHoverPhase ? "idle" : undefined;
  const morphProgress = inExpandedPhase ? expandSpring : inHoverPhase ? hoverSpring : 1;

  const camZoom = clampedInterpolate(frame, [0, 62, 118, 330], [1.14, 1.26, 1.35, 1.35]);
  const panY9 = clampedInterpolate(frame, [0, 118], [24, 58]);
  const panY16 = clampedInterpolate(frame, [0, 118], [16, 72]);

  const stageW = layout === "9x16" ? 1080 : 960;
  const stageH = layout === "9x16" ? 960 : 600;
  const baseScale = layout === "9x16" ? 0.96 : 0.82;

  const cursorSlot = (
    <AnimatedCursor
      keyframes={[
        { frame: 0, x: 690, y: 245 },
        { frame: 22, x: 540, y: 14 },
        { frame: 64, x: 540, y: 22, clickAtFrame: 64 },
        { frame: 145, x: 590, y: 108, clickAtFrame: 145 },
        { frame: 220, x: 590, y: 158, clickAtFrame: 220 },
        { frame: 308, x: 855, y: 54 },
      ]}
      scale={1.35}
    />
  );

  const headerBlock = (
    <div className="flex flex-col gap-4">
      <FeatureBadge
        label="NOTCH ATAS LAYAR // RINGKAS KE EXPAND"
        accentColor={GILI_ACCENTS.cyan}
        fontSize={preset.badgeSize}
      />
      <KineticHeadline
        lines={["Standby super slim.", "Hover dikit, langsung kebuka."]}
        subtitle="Dari musik, Wi-Fi, Mode Fokus, sampai Hotspot tinggal klik di bezel atas."
        accentWord="langsung"
        accentColor={GILI_ACCENTS.cyan}
        fontSize={layout === "9x16" ? 58 : 50}
        subtitleSize={preset.subheadlineSize}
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
      notchSlot={
        <GiliNotchShowcase
          panel={panel}
          morphFromState={morphFrom}
          morphProgress={morphProgress}
          theme="solid"
          scale={1}
          focusMode={frame >= 145 ? "DND" : "Normal"}
          isHotspotOn={frame >= 220}
        />
      }
      dockSlot={<GiliDockShowcase variant="solidAnchored" width={1080} scale={1} />}
      cursorSlot={cursorSlot}
    />
  );

  return <PioneerSplitLayout layout={layout} visual={laptopStage} copy={headerBlock} />;
};
