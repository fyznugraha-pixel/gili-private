import React, { useMemo } from "react";
import { useCurrentFrame, useVideoConfig } from "remotion";
import { DEMO_TODO_ITEMS } from "../../shims/giliDemoFixtures";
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

interface SceneProps {
  layout: VideoLayoutMode;
}

export const S05ProductivityScene: React.FC<SceneProps> = ({ layout }) => {
  const frame = useCurrentFrame();
  const { fps } = useVideoConfig();
  const preset = getLayoutPreset(layout);

  const isTodoPhase = frame >= 145 && frame < 285;
  const isAiPhase = frame >= 285 && frame < 390;
  const isSweepPhase = frame >= 390;

  const todoDoneClicked = frame >= 210;
  const dynamicTodos = useMemo(
    () =>
      DEMO_TODO_ITEMS.map((item, idx) =>
        idx === 1 ? { ...item, completed: todoDoneClicked } : item
      ),
    [todoDoneClicked]
  );

  const morphWater = giliSpring(frame, fps, "smooth", 4);
  const morphTodo = giliSpring(frame, fps, "smooth", 145);
  const morphAi = giliSpring(frame, fps, "smooth", 285);
  const morphIdle = giliSpring(frame, fps, "smooth", 390);

  const isWaterIntroIdle = frame < 4;
  const panel = isSweepPhase
    ? "idle_media"
    : isAiPhase
    ? "quick_ai"
    : isTodoPhase
    ? "quick_todo"
    : isWaterIntroIdle
    ? "idle_media"
    : "water_toast";

  const morphFrom = isSweepPhase
    ? "quick_ai"
    : isAiPhase
    ? "quick_todo"
    : isTodoPhase
    ? "water_toast"
    : isWaterIntroIdle
    ? undefined
    : "idle";

  const morphProgress = isSweepPhase
    ? morphIdle
    : isAiPhase
    ? morphAi
    : isTodoPhase
    ? morphTodo
    : isWaterIntroIdle
    ? 1
    : morphWater;

  const camZoom = isSweepPhase
    ? clampedInterpolate(frame, [390, 450], [1.32, 1.26])
    : clampedInterpolate(frame, [0, 36], [1.36, 1.32]);

  const panY9 = isSweepPhase ? clampedInterpolate(frame, [390, 450], [64, -115]) : 64;
  const panY16 = isSweepPhase
    ? clampedInterpolate(frame, [390, 450], [62, -80])
    : clampedInterpolate(frame, [0, 36], [72, 62]);

  const stageW = layout === "9x16" ? 1080 : 960;
  const stageH = layout === "9x16" ? 960 : 600;
  const baseScale = layout === "9x16" ? 0.96 : 0.82;

  const cursorSlot = (
    <AnimatedCursor
      keyframes={[
        { frame: 0, x: 640, y: 185 },
        { frame: 90, x: 720, y: 58, clickAtFrame: 90 },
        { frame: 145, x: 540, y: 120 },
        { frame: 210, x: 325, y: 168, clickAtFrame: 210 },
        { frame: 285, x: 540, y: 82 },
        { frame: 450, x: 540, y: 540 },
      ]}
      scale={1.32}
    />
  );

  const badgeText = isAiPhase || isSweepPhase
    ? "AI CHAT KILAT // CTRL+ALT+A"
    : isTodoPhase
    ? "QUICK TO-DO // CTRL+ALT+T"
    : "PENGINGAT HIDRASI // ISLAND TOAST";

  const headlineLines = isAiPhase || isSweepPhase
    ? ["Shortcut Ctrl+Alt+A,", "panggil AI instan di atas."]
    : isTodoPhase
    ? ["Catat To-Do harian,", "checklist langsung kelar."]
    : ["Pengingat minum & fokus,", "nongol sopan pas lo butuh."];

  const subtitleText = isAiPhase || isSweepPhase
    ? "Sekarang kita meluncur turun ke Taskbar Dock Gili di bezel bawah."
    : isTodoPhase
    ? "Buka tugas cepat pakai shortcut keyboard tanpa keluar dari kerjaan utama."
    : "Water reminder dan notifikasi ringan muncul rapi lalu menyusut balik otomatis.";

  const headerBlock = (
    <div className="flex flex-col gap-4">
      <FeatureBadge
        label={badgeText}
        accentColor={isAiPhase ? GILI_ACCENTS.cyan : GILI_ACCENTS.teal}
        fontSize={preset.badgeSize}
      />
      <KineticHeadline
        key={isAiPhase ? "s05-ai" : isTodoPhase ? "s05-todo" : "s05-water"}
        lines={headlineLines}
        subtitle={subtitleText}
        accentWord={isAiPhase ? "instan" : isTodoPhase ? "kelar." : "sopan"}
        accentColor={isAiPhase ? GILI_ACCENTS.cyan : GILI_ACCENTS.teal}
        fontSize={layout === "9x16" ? 56 : 48}
        subtitleSize={preset.subheadlineSize}
        delayFrames={isAiPhase ? 285 : isTodoPhase ? 145 : 0}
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
      notchSlot={
        <GiliNotchShowcase
          panel={panel}
          morphFromState={morphFrom}
          morphProgress={morphProgress}
          theme="solid"
          isIsland={panel === "water_toast"}
          scale={1}
          todoItemsOverride={dynamicTodos}
        />
      }
      dockSlot={<GiliDockShowcase variant="solidAnchored" width={1080} scale={1} />}
      cursorSlot={cursorSlot}
    />
  );

  return <PioneerSplitLayout layout={layout} visual={laptopStage} copy={headerBlock} />;
};
