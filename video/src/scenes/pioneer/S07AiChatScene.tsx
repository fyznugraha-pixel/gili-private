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

const AI_PROMPT_FULL = "Masukin todo kirim build besok 14:00";
const AI_REPLY_PROSE =
  "Siap Faiz! Tugas kirim build besok jam 14:00 langsung gue masukin ke daftar To-Do lo.";
const AI_ACTION_BLOCK =
  '\n```gili_action\n{"action":"add_todo","params":{"text":"Kirim build besok jam 14:00","dueAt":"2026-11-16T14:00:00"}}\n```';

export const S07AiChatScene: React.FC<SceneProps> = ({ layout }) => {
  const frame = useCurrentFrame();
  const { fps } = useVideoConfig();
  const preset = getLayoutPreset(layout);

  const isFullChat = frame >= 305;
  const promptLen = Math.floor(
    clampedInterpolate(frame, [20, 112], [0, AI_PROMPT_FULL.length]),
  );
  const replyLen = Math.floor(
    clampedInterpolate(frame, [166, 248], [0, AI_REPLY_PROSE.length]),
  );

  const streamedReplyText =
    frame < 166
      ? ""
      : frame < 252
      ? AI_REPLY_PROSE.slice(0, replyLen)
      : `${AI_REPLY_PROSE}${AI_ACTION_BLOCK}`;

  const panel = isFullChat ? "ai_chat" : "quick_ai";
  const morphFrom =
    frame < 24
      ? "expanded"
      : frame >= 305 && frame < 332
      ? "quick_todo"
      : undefined;
  const morphProgress =
    frame < 24
      ? giliSpring(frame, fps, "smooth", 0)
      : frame >= 305 && frame < 332
      ? giliSpring(frame, fps, "smooth", 305)
      : 1;

  const camZoom = clampedInterpolate(frame, [0, 30, 305, 450], [1.38, 1.38, 1.32, 1.36]);
  const panY9 = clampedInterpolate(frame, [0, 305, 450], [76, 86, 74]);
  const panY16 = clampedInterpolate(frame, [0, 305, 450], [82, 92, 80]);

  const stageW = layout === "9x16" ? 1080 : 960;
  const stageH = layout === "9x16" ? 960 : 600;
  const baseScale = layout === "9x16" ? 0.96 : 0.82;

  const copyBlock = (
    <div className="flex flex-col gap-4">
      <FeatureBadge
        label={isFullChat ? "MULTI-PROVIDER AI CHAT" : "QUICK AI // CTRL + ALT + A"}
        accentColor={GILI_ACCENTS.sapphire}
        fontSize={preset.badgeSize}
      />
      <KineticHeadline
        key={isFullChat ? "s07-full" : "s07-quick"}
        lines={
          isFullChat
            ? ["OpenAI, Claude, Gemini", "bebas switch model."]
            : ["Tanya AI & eksekusi", "aksi di Notch langsung."]
        }
        subtitle={
          isFullChat
            ? "Butuh diskusi panjang? Buka panel AI penuh dengan riwayat chat dan router model."
            : "Ketik prompt lewat Ctrl+Alt+A, jawaban ngalir live sekaligus otomatis eksekusi To-Do."
        }
        accentWord={isFullChat ? "bebas" : "eksekusi"}
        accentColor={GILI_ACCENTS.sapphire}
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
          quickAiInteraction={{
            promptText: AI_PROMPT_FULL.slice(0, promptLen),
            submitted: frame >= 132,
            streamedReplyText,
            streamComplete: frame >= 252,
          }}
        />
      }
      dockSlot={<GiliDockShowcase variant="solidAnchored" width={1080} scale={1} />}
      cursorSlot={
        <AnimatedCursor
          keyframes={[
            { frame: 0, x: 680, y: 220 },
            { frame: 22, x: 465, y: 106 },
            { frame: 112, x: 465, y: 106 },
            { frame: 130, x: 752, y: 106, clickAtFrame: 132 },
            { frame: 280, x: 610, y: 240 },
            { frame: 335, x: 490, y: 295 },
            { frame: 450, x: 680, y: 220 },
          ]}
          scale={1.32}
        />
      }
    />
  );

  return <PioneerSplitLayout layout={layout} visual={stage} copy={copyBlock} />;
};
