import React from "react";
import { useCurrentFrame } from "remotion";
import { AnimatedCursor } from "../../components/base/AnimatedCursor";
import { FeatureBadge } from "../../components/base/FeatureBadge";
import { KineticHeadline } from "../../components/base/KineticHeadline";
import { LaptopViewportStage } from "../../components/base/LaptopViewportStage";
import { PioneerSplitLayout } from "../../components/base/PioneerSplitLayout";
import { DockShowcaseVariant, GiliDockShowcase } from "../../components/gili/GiliDockShowcase";
import { GiliNotchShowcase } from "../../components/gili/GiliNotchShowcase";
import { GiliSettingsWindowShowcase } from "../../components/gili/GiliSettingsWindowShowcase";
import { getLayoutPreset, VideoLayoutMode } from "../../theme/layoutPresets";
import { clampedInterpolate } from "../../theme/timing";
import { GILI_ACCENTS } from "../../theme/tokens";

interface SceneProps {
  layout: VideoLayoutMode;
}

const GREETING_NAME_FULL = "Faiz Dev";

export const S09SettingsWindowScene: React.FC<SceneProps> = ({ layout }) => {
  const frame = useCurrentFrame();
  const preset = getLayoutPreset(layout);

  const activeSection =
    frame < 215
      ? "appearance"
      : frame < 360
      ? "tabs"
      : frame < 490
      ? "idle"
      : frame < 605
      ? "general"
      : frame < 705
      ? "shortcuts"
      : "navbar";

  const scrollTop =
    activeSection === "appearance"
      ? clampedInterpolate(frame, [92, 128], [0, 820])
      : activeSection === "tabs"
      ? clampedInterpolate(frame, [245, 345], [0, 175])
      : activeSection === "idle"
      ? clampedInterpolate(frame, [388, 470], [0, 95])
      : activeSection === "general"
      ? 36
      : 0;

  const shapeMode = frame >= 62 && frame < 785 ? "island" : "notch";
  const surfacePreset = frame >= 122 && frame < 785 ? "liquid_glass" : "solid";
  const liquidBlurPx =
    frame >= 122 && frame < 785
      ? Math.round(clampedInterpolate(frame, [138, 198], [24, 68]))
      : 68;

  const greetingChars = Math.floor(
    clampedInterpolate(frame, [516, 572], [4, GREETING_NAME_FULL.length]),
  );

  const notchIsIsland = shapeMode === "island";
  const notchTheme = surfacePreset === "liquid_glass" ? "liquid" : "solid";
  const dockVariant: DockShowcaseVariant =
    frame >= 718 && frame < 776 ? "solidFloating" : "solidAnchored";

  const windowOpacity =
    frame < 22
      ? clampedInterpolate(frame, [0, 22], [0, 1])
      : clampedInterpolate(frame, [768, 808], [1, 0]);
  const windowScale =
    frame < 22
      ? clampedInterpolate(frame, [0, 22], [0.95, 1])
      : clampedInterpolate(frame, [768, 808], [1, 0.96]);

  const camZoom = clampedInterpolate(frame, [0, 26, 760, 840], [1.04, 1.06, 1.06, 1.26]);
  const panY9 = clampedInterpolate(frame, [0, 760, 840], [18, 18, -115]);
  const panY16 = clampedInterpolate(frame, [0, 760, 840], [10, 10, -80]);

  const copyStage =
    activeSection === "appearance"
      ? {
          badge: "SETTINGS WINDOW // ATUR SESUKAMU",
          accent: GILI_ACCENTS.sapphire,
          lines: ["Notch atau Island?", "Klik & atur live."],
          sub: "Pindah mode Menempel ke Melayang, aktifin Liquid Glass, sampai atur blur real-time.",
          word: "live.",
        }
      : activeSection === "tabs" || activeSection === "idle"
      ? {
          badge: "13 TAB & IDLE BAR MODULAR",
          accent: GILI_ACCENTS.lavender,
          lines: ["Susun 13 tab &", "widget Idle sesukamu."],
          sub: "Aktif-nonaktifkan tab di Notch, atur urutannya, plus kustom widget kiri-tengah-kanan.",
          word: "sesukamu.",
        }
      : activeSection === "navbar"
      ? {
          badge: "TASKBAR & DOCK MODULAR",
          accent: GILI_ACCENTS.emerald,
          lines: ["Bentuk Dock fleksibel,", "nempel apa melayang."],
          sub: "Atur posisi Dock, gaya Liquid Glass, dan modul sistem favorit langsung dari Settings.",
          word: "fleksibel,",
        }
      : {
          badge: "PINTASAN, SAPAAN & TASKBAR",
          accent: GILI_ACCENTS.emerald,
          lines: ["Sapaan personal", "plus hotkey super cepat."],
          sub: "Ketik nama sapaan kustom, sesuaikan shortcut global, dan atur Dock sesuai selera.",
          word: "hotkey",
        };

  const stageW = layout === "9x16" ? 1080 : 960;
  const stageH = layout === "9x16" ? 960 : 600;
  const baseScale = layout === "9x16" ? 0.96 : 0.82;

  const desktopSlot =
    windowOpacity > 0.01 ? (
      <div
        className="w-full h-full flex items-start justify-center"
        style={{
          paddingTop: 46,
          opacity: windowOpacity,
          transform: `scale(${windowScale})`,
          transformOrigin: "center center",
        }}
      >
        <GiliSettingsWindowShowcase
          activeSection={activeSection}
          scrollTop={scrollTop}
          shapeMode={shapeMode}
          surfacePreset={surfacePreset}
          liquidBlurPx={liquidBlurPx}
          toggledTabSwitchOffIndex={
            activeSection === "tabs" && frame >= 292 ? 4 : undefined
          }
          customGreetingName={
            activeSection === "general"
              ? GREETING_NAME_FULL.slice(0, greetingChars)
              : undefined
          }
          width={860}
          height={492}
        />
      </div>
    ) : undefined;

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
      desktopContentSlot={desktopSlot}
      notchSlot={
        <GiliNotchShowcase
          panel="idle_media"
          theme={notchTheme}
          isIsland={notchIsIsland}
          liquidBlurOverride={notchTheme === "liquid" ? liquidBlurPx : undefined}
          scale={1}
        />
      }
      dockSlot={<GiliDockShowcase variant={dockVariant} width={1080} scale={1} />}
      cursorSlot={
        <AnimatedCursor
          keyframes={[
            { frame: 0, x: 440, y: 290 },
            { frame: 58, x: 675, y: 265, clickAtFrame: 62 },
            { frame: 118, x: 785, y: 252, clickAtFrame: 122 },
            { frame: 140, x: 620, y: 392 },
            { frame: 196, x: 760, y: 392 },
            { frame: 220, x: 185, y: 185, clickAtFrame: 222 },
            { frame: 288, x: 740, y: 365, clickAtFrame: 292 },
            { frame: 366, x: 185, y: 265, clickAtFrame: 368 },
            { frame: 410, x: 620, y: 315 },
            { frame: 475, x: 660, y: 390 },
            { frame: 496, x: 185, y: 385, clickAtFrame: 498 },
            { frame: 525, x: 645, y: 345 },
            { frame: 608, x: 185, y: 455, clickAtFrame: 610 },
            { frame: 645, x: 635, y: 300 },
            { frame: 690, x: 665, y: 355 },
            { frame: 708, x: 185, y: 312, clickAtFrame: 710 },
            { frame: 760, x: 670, y: 290 },
            { frame: 840, x: 540, y: 540 },
          ]}
          scale={1.32}
        />
      }
    />
  );

  const copyBlock = (
    <div className="flex flex-col gap-4">
      <FeatureBadge
        label={copyStage.badge}
        accentColor={copyStage.accent}
        fontSize={preset.badgeSize}
      />
      <KineticHeadline
        key={copyStage.badge}
        lines={copyStage.lines}
        subtitle={copyStage.sub}
        accentWord={copyStage.word}
        accentColor={copyStage.accent}
        fontSize={layout === "9x16" ? 56 : 48}
        subtitleSize={preset.subheadlineSize}
      />
    </div>
  );

  return <PioneerSplitLayout layout={layout} visual={stage} copy={copyBlock} />;
};
