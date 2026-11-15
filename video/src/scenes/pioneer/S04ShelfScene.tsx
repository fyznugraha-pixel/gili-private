import React from "react";
import { FileText } from "lucide-react";
import { interpolate, useCurrentFrame, useVideoConfig } from "remotion";
import { GILI_ACCENTS } from "../../theme/tokens";
import { EASE_GILI_IN_OUT, clampedInterpolate, giliSpring } from "../../theme/timing";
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

export const S04ShelfScene: React.FC<SceneProps> = ({ layout }) => {
  const frame = useCurrentFrame();
  const { fps } = useVideoConfig();
  const preset = getLayoutPreset(layout);

  const dragProgress = interpolate(frame, [20, 92], [0, 1], {
    easing: EASE_GILI_IN_OUT,
    extrapolateLeft: "clamp",
    extrapolateRight: "clamp",
  });
  const isHoverNotch = frame >= 56 && frame < 92;
  const hoverReveal = giliSpring(frame, fps, "snappy", 56);
  const isDropped = frame >= 92;
  const dropExpand = giliSpring(frame, fps, "smooth", 92);
  const isQrMode = frame >= 175 && frame < 345;
  const isReceivingDone = frame >= 345;
  const isClosingToIdle = frame >= 422;
  const closeIdleSpring = giliSpring(frame, fps, "smooth", 422);

  const transferMode = isReceivingDone ? "receiving" : isQrMode ? "send" : "idle";
  const panel = isClosingToIdle
    ? "idle_media"
    : isDropped
    ? "drop_shelf"
    : isHoverNotch
    ? "hover_media"
    : "idle_media";
  const morphFrom = isClosingToIdle
    ? "expanded"
    : isDropped
    ? "hover"
    : isHoverNotch
    ? "idle"
    : undefined;
  const activeMorphProgress = isClosingToIdle
    ? closeIdleSpring
    : isDropped
    ? dropExpand
    : isHoverNotch
    ? hoverReveal
    : 1;

  const camZoom = clampedInterpolate(frame, [0, 92, 165], [1.14, 1.34, 1.36]);
  const panY9 = clampedInterpolate(frame, [0, 140], [32, 64]);
  const panY16 = clampedInterpolate(frame, [0, 140], [24, 72]);

  const dragX = interpolate(dragProgress, [0, 1], [720, 540]);
  const dragY = interpolate(dragProgress, [0, 1], [310, 48]);
  const dragOpacity =
    frame < 94
      ? interpolate(frame, [84, 94], [1, 0], {
          extrapolateLeft: "clamp",
          extrapolateRight: "clamp",
        })
      : 0;

  const stageW = layout === "9x16" ? 1080 : 960;
  const stageH = layout === "9x16" ? 960 : 600;
  const baseScale = layout === "9x16" ? 0.96 : 0.82;

  const dragFileGhost =
    dragOpacity > 0.01 ? (
      <div className="relative w-full h-full" style={{ zIndex: 80, pointerEvents: "none" }}>
        <div
          style={{
            position: "absolute",
            left: dragX + 18,
            top: dragY + 14,
            opacity: dragOpacity,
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
      </div>
    ) : undefined;

  const receivingProgress = isReceivingDone
    ? {
        "recv-1": {
          id: "recv-1",
          name: "Rencana_Produk.md",
          size: 49152,
          transferred: 49152,
          progress: 100,
          status: "completed" as const,
          device_name: "HP Studio",
          speed_formatted: "18.4 MB/s",
        },
      }
    : undefined;

  const cursorSlot = (
    <AnimatedCursor
      keyframes={[
        { frame: 0, x: 720, y: 310 },
        { frame: 20, x: 720, y: 310, clickAtFrame: 20 },
        { frame: 92, x: 540, y: 48 },
        { frame: 175, x: 780, y: 245, clickAtFrame: 175 },
        { frame: 345, x: 640, y: 185 },
      ]}
      scale={1.32}
    />
  );

  const isQrOrDone = isQrMode || isReceivingDone;

  const headerBlock = (
    <div className="flex flex-col gap-4">
      <FeatureBadge
        label={isQrOrDone ? "KIRIM KE HP // SCAN QR LAN" : "FILE SHELF // DROP & STASH KILAT"}
        accentColor={GILI_ACCENTS.lavender}
        fontSize={preset.badgeSize}
      />
      <KineticHeadline
        key={isQrOrDone ? "s04-qr" : "s04-drag"}
        lines={
          isQrOrDone
            ? ["Kirim file ke HP,", "tinggal scan QR LAN."]
            : ["Tarik file ke Notch,", "auto masuk rak aman."]
        }
        subtitle={
          isQrOrDone
            ? "Satu jaringan Wi-Fi lokal, file langsung pindah HP dan laptop tanpa kabel atau cloud."
            : "Stash PDF, gambar, atau catatan kerja sementara di bezel atas biar gampang ditarik lagi."
        }
        accentWord={isQrOrDone ? "scan" : "Notch,"}
        accentColor={GILI_ACCENTS.lavender}
        fontSize={layout === "9x16" ? 56 : 48}
        subtitleSize={preset.subheadlineSize}
        delayFrames={isQrOrDone ? 175 : 0}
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
      desktopContentSlot={dragFileGhost}
      notchSlot={
        <GiliNotchShowcase
          panel={panel}
          morphFromState={morphFrom}
          morphProgress={activeMorphProgress}
          theme="solid"
          scale={1}
          transferModalMode={transferMode}
          transferProgress={receivingProgress}
        />
      }
      dockSlot={<GiliDockShowcase variant="solidAnchored" width={1080} scale={1} />}
      cursorSlot={cursorSlot}
    />
  );

  return <PioneerSplitLayout layout={layout} visual={laptopStage} copy={headerBlock} />;
};
