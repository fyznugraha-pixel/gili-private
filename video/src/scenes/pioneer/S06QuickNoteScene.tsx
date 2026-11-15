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

const NOTE_TYPED_FULL = "Ide Rilis v2: Liquid Glass + Dock Floating";

export const S06QuickNoteScene: React.FC<SceneProps> = ({ layout }) => {
  const frame = useCurrentFrame();
  const { fps } = useVideoConfig();
  const preset = getLayoutPreset(layout);

  const isBoardView = frame >= 238;
  const typedCount = Math.floor(
    clampedInterpolate(frame, [18, 126], [0, NOTE_TYPED_FULL.length]),
  );

  const panel = isBoardView ? "mini_note" : "quick_note";
  const morphFrom =
    frame < 24
      ? "quick_todo"
      : frame >= 238 && frame < 264
      ? "quick_todo"
      : undefined;
  const morphProgress =
    frame < 24
      ? giliSpring(frame, fps, "smooth", 0)
      : frame >= 238 && frame < 264
      ? giliSpring(frame, fps, "smooth", 238)
      : 1;

  const camZoom = clampedInterpolate(frame, [0, 28, 240, 360], [1.38, 1.4, 1.36, 1.38]);
  const panY9 = clampedInterpolate(frame, [0, 240, 360], [74, 72, 76]);
  const panY16 = clampedInterpolate(frame, [0, 240, 360], [80, 78, 82]);

  const stageW = layout === "9x16" ? 1080 : 960;
  const stageH = layout === "9x16" ? 960 : 600;
  const baseScale = layout === "9x16" ? 0.96 : 0.82;

  const copyBlock = (
    <div className="flex flex-col gap-4">
      <FeatureBadge
        label={isBoardView ? "MINI NOTE // BOARD PINNED" : "QUICK NOTE // CTRL + SHIFT + N"}
        accentColor={GILI_ACCENTS.lavender}
        fontSize={preset.badgeSize}
      />
      <KineticHeadline
        key={isBoardView ? "s06-board" : "s06-quick"}
        lines={
          isBoardView
            ? ["Semua note warna-warni,", "rapi satu papan."]
            : ["Catatan kilat muncul,", "pilih warna & pin."]
        }
        subtitle={
          isBoardView
            ? "Card checklist dan catatan yang disematkan selalu nongkrong paling depan buat akses cepat."
            : "Tekan Ctrl+Shift+N buat nulis ide dadakan, ganti label warna, dan pin langsung di bezel atas."
        }
        accentWord={isBoardView ? "rapi" : "warna"}
        accentColor={GILI_ACCENTS.lavender}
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
          quickNoteInteraction={{
            typedText: NOTE_TYPED_FULL.slice(0, typedCount),
            color: frame >= 152 ? "coral" : "blue",
            pinned: frame >= 184,
            submitted: frame >= 212,
          }}
        />
      }
      dockSlot={<GiliDockShowcase variant="solidAnchored" width={1080} scale={1} />}
      cursorSlot={
        <AnimatedCursor
          keyframes={[
            { frame: 0, x: 470, y: 232 },
            { frame: 24, x: 460, y: 105 },
            { frame: 150, x: 356, y: 148, clickAtFrame: 152 },
            { frame: 182, x: 438, y: 148, clickAtFrame: 184 },
            { frame: 210, x: 726, y: 148, clickAtFrame: 212 },
            { frame: 256, x: 420, y: 210 },
            { frame: 360, x: 680, y: 220 },
          ]}
          scale={1.32}
        />
      }
    />
  );

  return <PioneerSplitLayout layout={layout} visual={stage} copy={copyBlock} />;
};
