import React from "react";
import { useCurrentFrame, useVideoConfig } from "remotion";
import { AnimatedCursor } from "../../components/base/AnimatedCursor";
import { FeatureBadge } from "../../components/base/FeatureBadge";
import { KineticHeadline } from "../../components/base/KineticHeadline";
import { LaptopViewportStage } from "../../components/base/LaptopViewportStage";
import { PioneerSplitLayout } from "../../components/base/PioneerSplitLayout";
import { GiliDockShowcase } from "../../components/gili/GiliDockShowcase";
import { GiliNotchShowcase } from "../../components/gili/GiliNotchShowcase";
import { getLayoutPreset, VideoLayoutMode } from "../../theme/layoutPresets";
import { clampedInterpolate, giliSpring } from "../../theme/timing";
import { GILI_ACCENTS } from "../../theme/tokens";

interface SceneProps {
  layout: VideoLayoutMode;
}

const TODO_TYPED_FULL = "Review UI Gili besok 14:00";

export const S05QuickTodoScene: React.FC<SceneProps> = ({ layout }) => {
  const frame = useCurrentFrame();
  const { fps } = useVideoConfig();
  const preset = getLayoutPreset(layout);

  const isQuickTodoStage = frame >= 95;
  const typedCount = Math.floor(
    clampedInterpolate(frame, [118, 218], [0, TODO_TYPED_FULL.length]),
  );

  const panel = isQuickTodoStage ? "quick_todo" : "water_toast";
  const morphFrom =
    frame < 26 ? "idle" : frame >= 95 && frame < 120 ? "water_toast" : undefined;
  const morphProgress =
    frame < 26
      ? giliSpring(frame, fps, "snappy", 0)
      : frame >= 95 && frame < 120
      ? giliSpring(frame, fps, "smooth", 95)
      : 1;

  const camZoom = clampedInterpolate(frame, [0, 35, 390], [1.36, 1.4, 1.38]);
  const panY9 = clampedInterpolate(frame, [0, 35, 390], [64, 72, 74]);
  const panY16 = clampedInterpolate(frame, [0, 35, 390], [72, 78, 80]);

  const stageW = layout === "9x16" ? 1080 : 960;
  const stageH = layout === "9x16" ? 960 : 600;
  const baseScale = layout === "9x16" ? 0.96 : 0.82;

  const copyBlock = (
    <div className="flex flex-col gap-4">
      <FeatureBadge
        label={
          isQuickTodoStage
            ? "QUICK TO-DO // CTRL + ALT + T"
            : "WATER TRACKER // BIAR GAK DEHIDRASI"
        }
        accentColor={isQuickTodoStage ? GILI_ACCENTS.sapphire : GILI_ACCENTS.emerald}
        fontSize={preset.badgeSize}
      />
      <KineticHeadline
        key={isQuickTodoStage ? "s05-todo" : "s05-water"}
        lines={
          isQuickTodoStage
            ? ["Ketik natural aja,", "tanggal langsung kebaca."]
            : ["Lagi fokus nugas?", "Gili ingetin minum."]
        }
        subtitle={
          isQuickTodoStage
            ? "Ngetik 'besok 14:00' langsung ke-parse jadi deadline + pengingat, tinggal simpan dan centang."
            : "Notifikasi hidrasi muncul halus di bezel atas biar lo tetap segar tanpa nutup kerjaan."
        }
        accentWord={isQuickTodoStage ? "natural" : "ingetin"}
        accentColor={isQuickTodoStage ? GILI_ACCENTS.sapphire : GILI_ACCENTS.emerald}
        fontSize={layout === "9x16" ? 56 : 48}
        subtitleSize={preset.subheadlineSize}
      />
    </div>
  );

  const stage = (
    <LaptopViewportStage
      width={stageW}
      height={stageH}
      baseScale={baseScale}
      zoom={camZoom}
      panY={layout === "9x16" ? panY9 : panY16}
      wallpaper="darkSapphire"
      showMockWorkspace
      framed
      notchSlot={
        <GiliNotchShowcase
          panel={panel}
          morphFromState={morphFrom}
          morphProgress={morphProgress}
          theme="solid"
          scale={1}
          quickTodoInteraction={{
            typedText: TODO_TYPED_FULL.slice(0, typedCount),
            submitted: frame >= 264,
            checkedSavedTask: frame >= 326,
          }}
        />
      }
      dockSlot={<GiliDockShowcase variant="solidAnchored" width={1080} scale={1} />}
      cursorSlot={
        <AnimatedCursor
          keyframes={[
            { frame: 0, x: 640, y: 185 },
            { frame: 48, x: 664, y: 62, clickAtFrame: 55 },
            { frame: 108, x: 460, y: 120 },
            { frame: 236, x: 460, y: 120 },
            { frame: 262, x: 742, y: 204, clickAtFrame: 264 },
            { frame: 320, x: 308, y: 259, clickAtFrame: 326 },
            { frame: 390, x: 308, y: 259 },
          ]}
          scale={1.32}
        />
      }
    />
  );

  return <PioneerSplitLayout layout={layout} visual={stage} copy={copyBlock} />;
};
