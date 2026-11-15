import React, { useMemo } from "react";
import { useCurrentFrame, useVideoConfig } from "remotion";
import { DEFAULT_NAVBAR_MODULES, NavbarConfig } from "../../../../src/types/navbar";
import { GILI_ACCENTS } from "../../theme/tokens";
import { clampedInterpolate, giliSpring } from "../../theme/timing";
import { VideoLayoutMode, getLayoutPreset } from "../../theme/layoutPresets";
import { AnimatedCursor } from "../../components/base/AnimatedCursor";
import { FeatureBadge } from "../../components/base/FeatureBadge";
import { KineticHeadline } from "../../components/base/KineticHeadline";
import { LaptopViewportStage } from "../../components/base/LaptopViewportStage";
import { PioneerSplitLayout } from "../../components/base/PioneerSplitLayout";
import { GiliDockShowcase, ModalCategoryLabel } from "../../components/gili/GiliDockShowcase";
import { GiliNotchShowcase } from "../../components/gili/GiliNotchShowcase";

interface SceneProps {
  layout: VideoLayoutMode;
}

const MODAL_STAGE_CSS = `
.s07-modal-only [data-taskbar-theme] > :not([data-gili-modal-stage]) {
  display: none !important;
}
.s07-modal-only [data-gili-modal-stage] {
  margin-top: 0 !important;
}
`;

export const S07ModulesGalleryScene: React.FC<SceneProps> = ({ layout }) => {
  const frame = useCurrentFrame();
  const { fps } = useVideoConfig();
  const preset = getLayoutPreset(layout);

  const isDenseDockPhase = frame >= 250;
  const activeCategory: ModalCategoryLabel =
    frame >= 170 ? "Produktif" : frame >= 95 ? "Sistem" : "Semua";

  const modalScrollY =
    frame >= 170
      ? clampedInterpolate(frame, [178, 240], [0, 38])
      : frame >= 95
      ? clampedInterpolate(frame, [104, 162], [0, 48])
      : clampedInterpolate(frame, [26, 88], [0, 128]);

  const richDockConfig = useMemo<Partial<NavbarConfig>>(
    () => ({
      modules: [
        { id: "startSearch", group: 1, enabled: true, view: "compact" },
        { id: "jaringan", group: 1, enabled: true, view: "full" },
        { id: "pinnedApps", group: 2, enabled: true, view: "compact" },
        { id: "pomodoro", group: 2, enabled: true, view: "full" },
        { id: "pantau_sistem", group: 2, enabled: true, view: "full" },
        { id: "gpu_suhu", group: 2, enabled: true, view: "full" },
        { id: "output_audio", group: 3, enabled: true, view: "full" },
        { id: "mode_fokus", group: 3, enabled: true, view: "full" },
        ...DEFAULT_NAVBAR_MODULES.filter((m) => m.group === 3),
      ],
    }),
    []
  );

  const modalReveal = giliSpring(frame, fps, "smooth", 0);
  const camZoom =
    frame < 250
      ? clampedInterpolate(frame, [0, 35], [1.1, layout === "9x16" ? 1.18 : 1.14])
      : frame < 375
      ? clampedInterpolate(frame, [250, 290], [layout === "9x16" ? 1.18 : 1.14, 1.48])
      : clampedInterpolate(frame, [375, 420], [1.48, 1.12]);

  const panX =
    frame < 250
      ? 0
      : frame < 375
      ? clampedInterpolate(frame, [295, 375], [92, -92])
      : clampedInterpolate(frame, [375, 420], [-92, 0]);
  const panY9 =
    frame < 250
      ? -6
      : frame < 375
      ? clampedInterpolate(frame, [250, 290], [-6, -98])
      : clampedInterpolate(frame, [375, 420], [-98, -20]);
  const panY16 =
    frame < 250
      ? -4
      : frame < 375
      ? clampedInterpolate(frame, [250, 290], [-4, -156])
      : clampedInterpolate(frame, [375, 420], [-156, -32]);

  const stageW = layout === "9x16" ? 1080 : 960;
  const stageH = layout === "9x16" ? 960 : 600;
  const baseScale = layout === "9x16" ? 0.96 : 0.82;

  const cursorSlot = (
    <AnimatedCursor
      keyframes={[
        { frame: 0, x: 540, y: 580 },
        { frame: 48, x: 460, y: 340 },
        { frame: 95, x: 452, y: 184, clickAtFrame: 95 },
        { frame: 170, x: 344, y: 184, clickAtFrame: 170 },
        { frame: 250, x: 540, y: 572, clickAtFrame: 252 },
        { frame: 365, x: 760, y: 582 },
        { frame: 420, x: 142, y: 594 },
      ]}
      scale={1.3}
    />
  );

  const badgeText = isDenseDockPhase
    ? "MODUL AKTIF // LANGSUNG NEMPEL DI DOCK"
    : `GALERI 40+ MODUL // KATEGORI: ${activeCategory.toUpperCase()}`;

  const headlineLines = isDenseDockPhase
    ? ["Tinggal colok widget,", "Dock lo jadi pusat kontrol."]
    : ["40+ modul siap tempel,", "pilih sesuai vibe kerja lo."];

  const subtitleText = isDenseDockPhase
    ? "Pomodoro, CPU/RAM, suhu GPU, jaringan, sama audio switcher tampil rapi sebaris."
    : "Mau produktif, pantau sistem, atau estetik audio tinggal filter dan tambah.";

  const headerBlock = (
    <div className="flex flex-col gap-4">
      <FeatureBadge
        label={badgeText}
        accentColor={isDenseDockPhase ? GILI_ACCENTS.teal : GILI_ACCENTS.sapphire}
        fontSize={preset.badgeSize}
      />
      <KineticHeadline
        key={isDenseDockPhase ? "s07b-dock" : "s07a-gallery"}
        lines={headlineLines}
        subtitle={subtitleText}
        accentWord={isDenseDockPhase ? "pusat" : "40+"}
        accentColor={isDenseDockPhase ? GILI_ACCENTS.teal : GILI_ACCENTS.sapphire}
        fontSize={layout === "9x16" ? 56 : 48}
        subtitleSize={preset.subheadlineSize}
        delayFrames={isDenseDockPhase ? 250 : 0}
      />
    </div>
  );

  const laptopStage = (
    <LaptopViewportStage
      width={stageW}
      height={stageH}
      baseScale={baseScale}
      zoom={camZoom}
      panX={panX}
      panY={layout === "9x16" ? panY9 : panY16}
      wallpaper="darkSapphire"
      showMockWorkspace
      framed
      desktopContentSlot={
        !isDenseDockPhase ? (
          <div
            className="s07-modal-only w-full h-full flex items-center justify-center pb-14"
            style={{
              opacity: modalReveal,
              transform: `scale(${0.95 + modalReveal * 0.05})`,
            }}
          >
            <style>{MODAL_STAGE_CSS}</style>
            <GiliDockShowcase
              variant="solidFloating"
              width={860}
              modalHeight={476}
              showAddModuleDialog
              activeModalCategory={activeCategory}
              modalScrollY={modalScrollY}
              configOverride={richDockConfig}
            />
          </div>
        ) : undefined
      }
      notchSlot={<GiliNotchShowcase panel="idle_media" theme="solid" scale={1} />}
      dockSlot={
        <GiliDockShowcase
          variant="solidFloating"
          width={1080}
          scale={1}
          configOverride={isDenseDockPhase && frame < 406 ? richDockConfig : undefined}
        />
      }
      dockBottomOffset={8}
      cursorSlot={cursorSlot}
    />
  );

  return <PioneerSplitLayout layout={layout} visual={laptopStage} copy={headerBlock} />;
};
