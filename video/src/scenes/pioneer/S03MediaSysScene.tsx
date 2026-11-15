import React from "react";
import { FileText } from "lucide-react";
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
import { GiliMiniPlayerShowcase } from "../../components/gili/GiliMiniPlayerShowcase";
import { GiliNotchShowcase } from "../../components/gili/GiliNotchShowcase";

interface SceneProps {
  layout: VideoLayoutMode;
}

export const S03MediaSysScene: React.FC<SceneProps> = ({ layout }) => {
  const frame = useCurrentFrame();
  const { fps } = useVideoConfig();
  const preset = getLayoutPreset(layout);

  const isControlIntroPhase = frame < 12;
  const isMediaPhase = frame >= 180 && frame < 360;
  const isMiniPlayerPhase = frame >= 360;
  const collapseToIdleSpring = giliSpring(frame, fps, "smooth", 360);
  const miniPlayerReveal =
    frame >= 468
      ? clampedInterpolate(frame, [468, 496], [1, 0])
      : giliSpring(frame, fps, "smooth", 372);
  const nextDragFileAppear = clampedInterpolate(frame, [486, 508], [0, 1]);

  const camZoom =
    frame < 355
      ? 1.35
      : frame < 460
      ? clampedInterpolate(frame, [355, 420], [1.35, 1.02])
      : clampedInterpolate(frame, [460, 510], [1.02, 1.14]);

  const panX =
    frame < 165
      ? clampedInterpolate(frame, [14, 90, 165], [0, -24, 0])
      : 0;

  const panY9 =
    frame < 355
      ? 58
      : frame < 460
      ? clampedInterpolate(frame, [355, 420], [58, 0])
      : clampedInterpolate(frame, [460, 510], [0, 32]);
  const panY16 =
    frame < 355
      ? 72
      : frame < 460
      ? clampedInterpolate(frame, [355, 420], [72, 0])
      : clampedInterpolate(frame, [460, 510], [0, 24]);

  const notchPanel = isMiniPlayerPhase
    ? "idle_media"
    : isMediaPhase
    ? "media_lyrics"
    : isControlIntroPhase
    ? "control_center"
    : "system_monitor";

  const stageW = layout === "9x16" ? 1080 : 960;
  const stageH = layout === "9x16" ? 960 : 600;
  const baseScale = layout === "9x16" ? 0.96 : 0.82;

  const badgeLabel = isMiniPlayerPhase
    ? "MINI PLAYER // CTRL+ALT+M"
    : isMediaPhase
    ? "MEDIA & LIRIK SINKRON"
    : "MONITOR SISTEM // REAL-TIME";

  const headlineLines = isMiniPlayerPhase
    ? ["Butuh layar lega?", "Shrink ke Mini Player."]
    : isMediaPhase
    ? ["Lirik lagu jalan bareng.", "Pas buat nemenin kerja."]
    : ["CPU 28%, RAM 54%, Wi-Fi.", "Semua kepantau di atas."];

  const subtitleText = isMiniPlayerPhase
    ? "Mini Player melayang mandiri lengkap sama lirik tersinkron biar kerjaan tetap fokus."
    : isMediaPhase
    ? "Kontrol play, progress, visualizer pulse, dan karaoke word-fill langsung dari Notch."
    : "Baca pemakaian CPU, RAM, proses teratas, serta speed jaringan secara real-time.";

  const cursorSlot = (
    <AnimatedCursor
      keyframes={[
        { frame: 0, x: 855, y: 54 },
        { frame: 12, x: 855, y: 54, clickAtFrame: 12 },
        { frame: 175, x: 816, y: 54, clickAtFrame: 180 },
        { frame: 356, x: 816, y: 54, clickAtFrame: 360 },
        { frame: 465, x: 860, y: 420 },
        { frame: 510, x: 720, y: 310 },
      ]}
      scale={1.32}
    />
  );

  const desktopOverlay =
    miniPlayerReveal > 0.02 || nextDragFileAppear > 0.01 ? (
      <div className="relative w-full h-full" style={{ pointerEvents: "none", zIndex: 22 }}>
        {miniPlayerReveal > 0.02 && (
          <div
            style={{
              position: "absolute",
              right: 28,
              bottom: 72,
              opacity: miniPlayerReveal,
              transform: `translateY(${(1 - miniPlayerReveal) * 18}px) scale(${0.92 + miniPlayerReveal * 0.08})`,
            }}
          >
            <GiliMiniPlayerShowcase mode="card" theme="liquid" scale={0.86} secondsOffset={46} />
          </div>
        )}
        {nextDragFileAppear > 0.01 && (
          <div
            style={{
              position: "absolute",
              left: 738,
              top: 324,
              opacity: nextDragFileAppear,
              display: "flex",
              alignItems: "center",
              gap: 8,
              padding: "8px 14px",
              borderRadius: 12,
              backgroundColor: "rgba(18, 25, 42, 0.96)",
              border: "1px solid rgba(56, 130, 246, 0.65)",
              boxShadow: "0 14px 32px rgba(0, 0, 0, 0.56)",
              color: "#f4f4f5",
              fontSize: 14,
              fontWeight: 600,
              whiteSpace: "nowrap",
            }}
          >
            <FileText size={16} color="#60a5fa" />
            <span>Brief_Desain.pdf</span>
          </div>
        )}
      </div>
    ) : undefined;

  const headerBlock = (
    <div className="flex flex-col gap-4">
      <FeatureBadge
        label={badgeLabel}
        accentColor={isMiniPlayerPhase || isMediaPhase ? GILI_ACCENTS.sapphire : GILI_ACCENTS.cyan}
        fontSize={preset.badgeSize}
      />
      <KineticHeadline
        key={isMiniPlayerPhase ? "s03-mini" : isMediaPhase ? "s03-media" : "s03-sys"}
        lines={headlineLines}
        subtitle={subtitleText}
        accentWord={isMiniPlayerPhase ? "Mini" : isMediaPhase ? "bareng." : "atas."}
        accentColor={isMiniPlayerPhase || isMediaPhase ? GILI_ACCENTS.sapphire : GILI_ACCENTS.cyan}
        fontSize={layout === "9x16" ? 56 : 48}
        subtitleSize={preset.subheadlineSize}
        delayFrames={isMiniPlayerPhase ? 360 : isMediaPhase ? 180 : 0}
      />
    </div>
  );

  const laptopStage = (
    <LaptopViewportStage
      width={stageW}
      height={stageH}
      baseScale={baseScale}
      zoom={camZoom}
      panX={layout === "9x16" ? panX : panX * 0.7}
      panY={layout === "9x16" ? panY9 : panY16}
      wallpaper="darkSapphire"
      showMockWorkspace
      framed
      desktopContentSlot={desktopOverlay}
      notchSlot={
        <GiliNotchShowcase
          panel={notchPanel}
          morphFromState={isMiniPlayerPhase ? "expanded" : undefined}
          morphProgress={isMiniPlayerPhase ? collapseToIdleSpring : 1}
          theme="solid"
          scale={1}
          focusMode={isControlIntroPhase ? "DND" : "Normal"}
          isHotspotOn={isControlIntroPhase}
          displayLevelOverride={isControlIntroPhase ? 86 : undefined}
          mediaSecondsOffset={32}
        />
      }
      dockSlot={<GiliDockShowcase variant="solidAnchored" width={1080} scale={1} />}
      cursorSlot={cursorSlot}
    />
  );

  return <PioneerSplitLayout layout={layout} visual={laptopStage} copy={headerBlock} />;
};
