import React from "react";
import { useCurrentFrame, useVideoConfig } from "remotion";
import { AnimatedCursor } from "../../components/base/AnimatedCursor";
import { FeatureBadge } from "../../components/base/FeatureBadge";
import { KineticHeadline } from "../../components/base/KineticHeadline";
import { LaptopViewportStage } from "../../components/base/LaptopViewportStage";
import { PioneerSplitLayout } from "../../components/base/PioneerSplitLayout";
import { GiliDockShowcase } from "../../components/gili/GiliDockShowcase";
import { GiliNotchShowcase, NotchPanelTab } from "../../components/gili/GiliNotchShowcase";
import { getLayoutPreset, VideoLayoutMode } from "../../theme/layoutPresets";
import { clampedInterpolate, giliSpring } from "../../theme/timing";
import { GILI_ACCENTS } from "../../theme/tokens";

interface SceneProps {
  layout: VideoLayoutMode;
}

const CLIPBOARD_QUERY_FULL = "Studio";

export const S08DailyToolsScene: React.FC<SceneProps> = ({ layout }) => {
  const frame = useCurrentFrame();
  const { fps } = useVideoConfig();
  const preset = getLayoutPreset(layout);

  const isClosing = frame >= 535;
  const beat: "pomodoro" | "clipboard" | "prayer" =
    frame < 185 ? "pomodoro" : frame < 385 ? "clipboard" : "prayer";

  const panel: NotchPanelTab = isClosing
    ? "idle_media"
    : beat === "pomodoro"
    ? "pomodoro"
    : beat === "clipboard"
    ? "clipboard"
    : "prayer_reminder";

  const morphFrom =
    frame < 24 ? "ai_chat" : isClosing ? "expanded" : undefined;
  const morphProgress =
    frame < 24
      ? giliSpring(frame, fps, "smooth", 0)
      : isClosing
      ? giliSpring(frame, fps, "smooth", 535)
      : 1;

  const camZoom = clampedInterpolate(frame, [0, 490, 570], [1.36, 1.36, 1.04]);
  const panY9 = clampedInterpolate(frame, [0, 490, 570], [74, 74, 18]);
  const panY16 = clampedInterpolate(frame, [0, 490, 570], [80, 80, 10]);

  const queryChars = Math.floor(
    clampedInterpolate(frame, [212, 260], [0, CLIPBOARD_QUERY_FULL.length]),
  );

  const badgeLabel =
    beat === "pomodoro"
      ? "POMODORO // FOKUS TERARAH"
      : beat === "clipboard"
      ? "CLIPBOARD HISTORY // AUTO CATCH"
      : "JADWAL SHOLAT // KOTA OTOMATIS";

  const accentColor =
    beat === "pomodoro"
      ? GILI_ACCENTS.crimson
      : beat === "clipboard"
      ? GILI_ACCENTS.sapphire
      : GILI_ACCENTS.emerald;

  const lines =
    beat === "pomodoro"
      ? ["Sesi fokus 25 menit", "langsung di Notch."]
      : beat === "clipboard"
      ? ["Ketik kata kunci,", "copas lama ketemu."]
      : ["Imsak sampai Isya", "selalu ke-track."];

  const subtitle =
    beat === "pomodoro"
      ? "Link ke task To-Do aktif dan otomatis mute notifikasi biar sesi deep work aman."
      : beat === "clipboard"
      ? "Semua teks & link yang pernah disalin tersimpan rapi tinggal cari, pin, atau copy ulang."
      : "Jadwal 5 waktu sholat harian plus countdown adzan muncul natural di bezel atas.";

  const accentWord =
    beat === "pomodoro" ? "fokus" : beat === "clipboard" ? "ketemu." : "ke-track.";

  const stageW = layout === "9x16" ? 1080 : 960;
  const stageH = layout === "9x16" ? 960 : 600;
  const baseScale = layout === "9x16" ? 0.96 : 0.82;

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
          pomodoroState={{
            mode: "focus",
            remainingSeconds: 1500 - Math.floor(clampedInterpolate(frame, [0, 180], [0, 6])),
            totalSeconds: 1500,
            isRunning: true,
            currentCycleSession: 2,
          }}
          clipboardSearchText={
            beat === "clipboard" ? CLIPBOARD_QUERY_FULL.slice(0, queryChars) : ""
          }
        />
      }
      dockSlot={<GiliDockShowcase variant="solidAnchored" width={1080} scale={1} />}
      cursorSlot={
        <AnimatedCursor
          keyframes={[
            { frame: 0, x: 680, y: 220 },
            { frame: 185, x: 748, y: 42, clickAtFrame: 185 },
            { frame: 208, x: 430, y: 120 },
            { frame: 330, x: 650, y: 185, clickAtFrame: 335 },
            { frame: 385, x: 748, y: 42, clickAtFrame: 385 },
            { frame: 490, x: 540, y: 175 },
            { frame: 570, x: 440, y: 290 },
          ]}
          scale={1.32}
        />
      }
    />
  );

  const copyBlock = (
    <div className="flex flex-col gap-4">
      <FeatureBadge label={badgeLabel} accentColor={accentColor} fontSize={preset.badgeSize} />
      <KineticHeadline
        key={`s08-${beat}`}
        lines={lines}
        subtitle={subtitle}
        accentWord={accentWord}
        accentColor={accentColor}
        fontSize={layout === "9x16" ? 56 : 48}
        subtitleSize={preset.subheadlineSize}
      />
    </div>
  );

  return <PioneerSplitLayout layout={layout} visual={stage} copy={copyBlock} />;
};
