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

const ClutteredWindowsOverlay: React.FC<{ opacity: number }> = ({ opacity }) => {
  if (opacity <= 0.01) return null;

  return (
    <div style={{ position: "absolute", inset: 0, opacity, pointerEvents: "none", zIndex: 18 }}>
      <div
        style={{
          position: "absolute",
          left: 88,
          top: 74,
          width: 470,
          height: 310,
          borderRadius: 10,
          backgroundColor: "#1b202c",
          border: "1px solid rgba(255, 255, 255, 0.14)",
          boxShadow: "0 18px 40px rgba(0, 0, 0, 0.5)",
          padding: 14,
        }}
      >
        <div style={{ height: 10, width: "38%", borderRadius: 4, backgroundColor: "rgba(255,255,255,0.22)" }} />
        <div style={{ marginTop: 18, height: 18, width: "86%", borderRadius: 6, backgroundColor: "rgba(255,255,255,0.09)" }} />
        <div style={{ marginTop: 10, height: 12, width: "70%", borderRadius: 6, backgroundColor: "rgba(255,255,255,0.06)" }} />
        <div style={{ marginTop: 18, height: 180, width: "100%", borderRadius: 8, backgroundColor: "rgba(15,23,42,0.72)" }} />
      </div>

      <div
        style={{
          position: "absolute",
          right: 76,
          top: 138,
          width: 500,
          height: 325,
          borderRadius: 10,
          backgroundColor: "#232836",
          border: "1px solid rgba(255, 255, 255, 0.18)",
          boxShadow: "0 22px 46px rgba(0, 0, 0, 0.6)",
          padding: 14,
        }}
      >
        <div style={{ display: "flex", justifyContent: "space-between", alignItems: "center" }}>
          <div style={{ height: 10, width: "44%", borderRadius: 4, backgroundColor: "rgba(255,255,255,0.28)" }} />
          <div style={{ display: "flex", gap: 8 }}>
            <div style={{ width: 10, height: 10, borderRadius: 2, backgroundColor: "rgba(255,255,255,0.2)" }} />
            <div style={{ width: 10, height: 10, borderRadius: 2, backgroundColor: "rgba(255,255,255,0.2)" }} />
          </div>
        </div>
        <div style={{ marginTop: 22, display: "grid", gridTemplateColumns: "1fr 1fr", gap: 12 }}>
          <div style={{ height: 112, borderRadius: 8, backgroundColor: "rgba(255,255,255,0.07)" }} />
          <div style={{ height: 112, borderRadius: 8, backgroundColor: "rgba(255,255,255,0.07)" }} />
          <div style={{ height: 112, borderRadius: 8, backgroundColor: "rgba(255,255,255,0.05)", gridColumn: "span 2" }} />
        </div>
      </div>

      <div
        style={{
          position: "absolute",
          left: 0,
          right: 0,
          bottom: 0,
          height: 44,
          backgroundColor: "#181a20",
          borderTop: "1px solid rgba(255, 255, 255, 0.14)",
          display: "flex",
          alignItems: "center",
          justifyContent: "space-between",
          padding: "0 20px",
        }}
      >
        <div style={{ display: "flex", alignItems: "center", gap: 10 }}>
          {[0, 1, 2, 3, 4, 5].map((i) => (
            <div
              key={i}
              style={{
                width: 24,
                height: 24,
                borderRadius: 4,
                backgroundColor: i === 0 ? "rgba(96, 165, 250, 0.35)" : "rgba(255, 255, 255, 0.14)",
              }}
            />
          ))}
        </div>
        <div style={{ width: 92, height: 12, borderRadius: 4, backgroundColor: "rgba(255, 255, 255, 0.18)" }} />
      </div>
    </div>
  );
};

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
      desktopContentSlot={<ClutteredWindowsOverlay opacity={clutterOpacity} />}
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
