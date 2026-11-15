import React from "react";
import { Img, staticFile, useCurrentFrame, useVideoConfig } from "remotion";
import { GILI_ACCENTS, GILI_TYPOGRAPHY } from "../../theme/tokens";
import { clampedInterpolate, giliSpring } from "../../theme/timing";
import { VideoLayoutMode, getLayoutPreset } from "../../theme/layoutPresets";
import { FeatureBadge } from "../../components/base/FeatureBadge";
import { KineticHeadline } from "../../components/base/KineticHeadline";
import { LaptopViewportStage } from "../../components/base/LaptopViewportStage";
import { PioneerSplitLayout } from "../../components/base/PioneerSplitLayout";
import { GiliDockShowcase } from "../../components/gili/GiliDockShowcase";
import { GiliNotchShowcase } from "../../components/gili/GiliNotchShowcase";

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

  const comparisonHeader = (
    <div className="flex flex-col gap-3">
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

  const renderModeSpecimen = (mode: "solid" | "liquid", reveal: number) => {
    const isLiquid = mode === "liquid";
    const notchScale = layout === "9x16" ? 1.06 : 0.86;
    const dockScale = layout === "9x16" ? 0.96 : 0.78;

    return (
      <div
        className="w-full rounded-[24px] p-5 flex flex-col items-center gap-4"
        style={{
          border: `1px solid ${
            isLiquid ? "rgba(124, 179, 250, 0.32)" : "rgba(255, 255, 255, 0.12)"
          }`,
          backgroundColor: isLiquid
            ? "rgba(255, 255, 255, 0.05)"
            : "rgba(9, 12, 20, 0.72)",
          opacity: reveal,
          transform: `translateY(${(1 - reveal) * 20}px)`,
        }}
      >
        <div className="w-full flex items-center justify-between px-2">
          <span
            style={{
              fontFamily: GILI_TYPOGRAPHY.fontFamily,
              fontSize: 16,
              fontWeight: 700,
              letterSpacing: "0.08em",
              color: isLiquid ? "#7cb3fa" : "#a1a1aa",
            }}
          >
            {isLiquid ? "LIQUID GLASS (ISLAND + FLOATING)" : "SOLID OBSIDIAN (DEFAULT)"}
          </span>
          <span
            style={{
              fontFamily: GILI_TYPOGRAPHY.fontFamily,
              fontSize: 14,
              color: "#94a3b8",
            }}
          >
            {isLiquid ? "Backdrop blur aktif" : "Kontras tinggi matte"}
          </span>
        </div>

        <GiliNotchShowcase
          panel="idle_media"
          theme={mode}
          isIsland={isLiquid}
          scale={notchScale}
        />

        <GiliDockShowcase
          variant={isLiquid ? "liquidFloating" : "solidFloating"}
          width={760}
          scale={dockScale}
        />
      </div>
    );
  };

  const brandAndCta = (
    <div
      className="flex flex-col gap-4"
      style={{
        alignItems: "flex-start",
        textAlign: "left",
        opacity: finalePop,
        transform: `translateY(${(1 - finalePop) * 18}px)`,
      }}
    >
      <div className="flex items-center gap-4">
        <Img
          src={staticFile("gili-icons/gili-icon-small.svg")}
          style={{ width: 58, height: 58, flexShrink: 0 }}
        />
        <div className="flex flex-col text-left">
          <span
            style={{
              fontFamily: GILI_TYPOGRAPHY.fontFamily,
              fontSize: 34,
              fontWeight: 800,
              letterSpacing: "-0.02em",
              color: "#ffffff",
              lineHeight: 1.05,
            }}
          >
            GILI
          </span>
          <span
            style={{
              fontFamily: GILI_TYPOGRAPHY.fontFamily,
              fontSize: 17,
              fontWeight: 500,
              color: "#cbd5e1",
            }}
          >
            Dynamic Notch + Taskbar Dock untuk Windows 11
          </span>
        </div>
      </div>

      <KineticHeadline
        key="s09-finale-copy"
        lines={["Setup Windows lo,", "rapi, cepat, estetik."]}
        subtitle="Dari kontrol media, kirim file LAN QR, sampai 40+ modul taskbar dalam satu app ringan."
        accentWord="estetik."
        accentColor={GILI_ACCENTS.teal}
        align="left"
        fontSize={layout === "9x16" ? 54 : 50}
        subtitleSize={preset.subheadlineSize}
        delayFrames={180}
      />

      <div
        style={{
          marginTop: 4,
          padding: "14px 28px",
          borderRadius: 9999,
          background: `linear-gradient(135deg, ${GILI_ACCENTS.sapphire} 0%, ${GILI_ACCENTS.teal} 100%)`,
          color: "#ffffff",
          fontFamily: GILI_TYPOGRAPHY.fontFamily,
          fontSize: layout === "9x16" ? 23 : 22,
          fontWeight: 700,
          letterSpacing: "-0.01em",
          boxShadow: "0 14px 36px rgba(56, 130, 246, 0.35)",
        }}
      >
        Cek link di bio atau pin komentar!
      </div>
    </div>
  );

  const finaleLaptop = (
    <div
      style={{
        opacity: finalePop,
        transform: `scale(${0.94 + finalePop * 0.06})`,
      }}
    >
      <LaptopViewportStage
        width={stageW}
        height={stageH}
        baseScale={baseScale}
        zoom={1}
        wallpaper="vibrantLiquid"
        showMockWorkspace
        framed={false}
        notchSlot={<GiliNotchShowcase panel="idle_media" theme="liquid" isIsland scale={1} />}
        dockSlot={<GiliDockShowcase variant="liquidFloating" width={1080} scale={1} />}
      />
    </div>
  );

  const comparisonVisual = (
    <div
      className="relative flex flex-col gap-5 items-center justify-center"
      style={{
        width: layout === "9x16" ? 1020 : "100%",
        opacity: compareOpacity,
      }}
    >
      {handoffLaptopOpacity > 0.01 && (
        <div
          style={{
            position: "absolute",
            inset: 0,
            display: "flex",
            alignItems: "center",
            justifyContent: "center",
            opacity: handoffLaptopOpacity,
            transform: `scale(${0.95 + handoffLaptopOpacity * 0.05})`,
            pointerEvents: "none",
          }}
        >
          <LaptopViewportStage
            width={stageW}
            height={stageH}
            baseScale={baseScale}
            zoom={1}
            wallpaperMix={handoffWallpaperMix}
            showMockWorkspace
            framed
            notchSlot={<GiliNotchShowcase panel="idle_media" theme="solid" scale={1} />}
            dockSlot={<GiliDockShowcase variant="solidFloating" width={1080} scale={1} />}
            dockBottomOffset={8}
          />
        </div>
      )}
      {renderModeSpecimen("solid", solidPop)}
      {renderModeSpecimen("liquid", liquidPop)}
    </div>
  );

  const comparisonCopy = (
    <div style={{ opacity: compareOpacity }}>{comparisonHeader}</div>
  );

  return (
    <PioneerSplitLayout
      layout={layout}
      visual={isFinaleHero ? finaleLaptop : comparisonVisual}
      copy={isFinaleHero ? brandAndCta : comparisonCopy}
      topVisualHeight={isFinaleHero ? 960 : 990}
      copyTop={isFinaleHero ? 1084 : 1128}
    />
  );
};
