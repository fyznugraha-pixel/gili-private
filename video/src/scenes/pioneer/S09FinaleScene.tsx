import React from "react";
import { useCurrentFrame, useVideoConfig } from "remotion";
import { GILI_ACCENTS } from "../../theme/tokens";
import { clampedInterpolate, giliSpring } from "../../theme/timing";
import { VideoLayoutMode, getLayoutPreset } from "../../theme/layoutPresets";
import { FeatureBadge } from "../../components/base/FeatureBadge";
import { KineticHeadline } from "../../components/base/KineticHeadline";
import { PioneerSplitLayout } from "../../components/base/PioneerSplitLayout";
import {
  FinaleHeroCta,
  FinaleHeroLaptop,
  SolidVsLiquidComparison,
} from "../../components/base/SolidLiquidFinaleStage";

interface SceneProps {
  layout: VideoLayoutMode;
}

export const S09FinaleScene: React.FC<SceneProps> = ({ layout }) => {
  const frame = useCurrentFrame();
  const { fps } = useVideoConfig();
  const preset = getLayoutPreset(layout);

  const isFinaleHero = frame >= 175;
  const handoffLaptopOpacity = clampedInterpolate(frame, [0, 22], [1, 0]);
  const handoffWallpaperMix = clampedInterpolate(frame, [0, 26], [0.25, 1]);
  const compareOpacity = clampedInterpolate(frame, [158, 178], [1, 0]);
  const solidPop = giliSpring(frame, fps, "smooth", 4);
  const liquidPop = giliSpring(frame, fps, "smooth", 42);
  const finalePop = giliSpring(frame, fps, "gentle", 176);

  const stageW = layout === "9x16" ? 1080 : 960;
  const stageH = layout === "9x16" ? 960 : 600;
  const baseScale = layout === "9x16" ? 0.96 : 0.82;

  const comparisonCopy = (
    <div style={{ opacity: compareOpacity }} className="flex flex-col gap-3">
      <FeatureBadge
        label="2 TEMA TAMPILAN // PILIH VIBE LO"
        accentColor={GILI_ACCENTS.lavender}
        fontSize={preset.badgeSize}
      />
      <KineticHeadline
        key="s09-compare"
        lines={["Solid pekat yang clean,", "atau Liquid Glass yang nge-blur."]}
        subtitle="Atur tema terpisah buat Notch dan Dock, plus ikutin wallpaper desktop otomatis."
        accentWord="Liquid"
        accentColor={GILI_ACCENTS.lavender}
        fontSize={layout === "9x16" ? 54 : 46}
        subtitleSize={preset.subheadlineSize}
      />
    </div>
  );

  return (
    <PioneerSplitLayout
      layout={layout}
      visual={
        isFinaleHero ? (
          <FinaleHeroLaptop
            stageW={stageW}
            stageH={stageH}
            baseScale={baseScale}
            finalePop={finalePop}
          />
        ) : (
          <SolidVsLiquidComparison
            layout={layout}
            stageW={stageW}
            stageH={stageH}
            baseScale={baseScale}
            compareOpacity={compareOpacity}
            solidPop={solidPop}
            liquidPop={liquidPop}
            handoffLaptopOpacity={handoffLaptopOpacity}
            handoffWallpaperMix={handoffWallpaperMix}
          />
        )
      }
      copy={
        isFinaleHero ? (
          <FinaleHeroCta
            layout={layout}
            finalePop={finalePop}
            subtitleSize={preset.subheadlineSize}
            headlineDelayFrames={180}
          />
        ) : (
          comparisonCopy
        )
      }
      topVisualHeight={isFinaleHero ? 960 : 990}
      copyTop={isFinaleHero ? 1084 : 1128}
    />
  );
};
