import React from "react";
import { AbsoluteFill, Sequence, useCurrentFrame } from "remotion";
import { SoundtrackLayer } from "../audio/SoundtrackLayer";
import { GiliWallpaper } from "../components/base/GiliWallpaper";
import { GiliNativeHost } from "../components/gili/GiliNativeHost";
import { VideoLayoutMode } from "../theme/layoutPresets";
import { clampedInterpolate } from "../theme/timing";
import { S01HookScene } from "./pioneer/S01HookScene";
import { S02NotchScene } from "./pioneer/S02NotchScene";
import { S03MediaSysScene } from "./pioneer/S03MediaSysScene";
import { S04ShelfScene } from "./pioneer/S04ShelfScene";
import { S05QuickTodoScene } from "./pioneer/S05QuickTodoScene";
import { S06QuickNoteScene } from "./pioneer/S06QuickNoteScene";
import { S07AiChatScene } from "./pioneer/S07AiChatScene";
import { S07DockScene } from "./pioneer/S07DockScene";
import { S07ModulesGalleryScene } from "./pioneer/S07ModulesGalleryScene";
import { S08DailyToolsScene } from "./pioneer/S08DailyToolsScene";
import { S08FlyoutsScene } from "./pioneer/S08FlyoutsScene";
import { S09FinaleScene } from "./pioneer/S09FinaleScene";
import { S09SettingsWindowScene } from "./pioneer/S09SettingsWindowScene";
import { V5_EXTENDED_SFX_CUES } from "./v5ExtendedSfxCues";

export interface V5ExtendedProps {
  layout?: VideoLayoutMode;
  withAudio?: boolean;
}

export const V5ExtendedScene: React.FC<V5ExtendedProps> = ({
  layout = "9x16",
  withAudio = true,
}) => {
  const frame = useCurrentFrame();

  const settingsLiquid =
    0.58 *
    clampedInterpolate(frame, [3420, 3455], [0, 1]) *
    clampedInterpolate(frame, [4045, 4085], [1, 0]);
  const dockLiquid =
    clampedInterpolate(frame, [4340, 4380], [0, 1]) *
    clampedInterpolate(frame, [4528, 4558], [1, 0]);
  const finaleLiquid = clampedInterpolate(frame, [5384, 5426], [0, 1]);
  const vibrantMix = Math.max(settingsLiquid, dockLiquid, finaleLiquid);

  return (
    <AbsoluteFill>
      <GiliWallpaper vibrantMix={vibrantMix} />
      {withAudio && <SoundtrackLayer cues={V5_EXTENDED_SFX_CUES} />}

      <GiliNativeHost className="w-full h-full">
        <Sequence durationInFrames={240}>
          <S01HookScene layout={layout} />
        </Sequence>
        <Sequence from={240} durationInFrames={330}>
          <S02NotchScene layout={layout} />
        </Sequence>
        <Sequence from={570} durationInFrames={510}>
          <S03MediaSysScene layout={layout} />
        </Sequence>
        <Sequence from={1080} durationInFrames={450}>
          <S04ShelfScene layout={layout} />
        </Sequence>
        <Sequence from={1530} durationInFrames={390}>
          <S05QuickTodoScene layout={layout} />
        </Sequence>
        <Sequence from={1920} durationInFrames={360}>
          <S06QuickNoteScene layout={layout} />
        </Sequence>
        <Sequence from={2280} durationInFrames={450}>
          <S07AiChatScene layout={layout} />
        </Sequence>
        <Sequence from={2730} durationInFrames={570}>
          <S08DailyToolsScene layout={layout} />
        </Sequence>
        <Sequence from={3300} durationInFrames={840}>
          <S09SettingsWindowScene layout={layout} />
        </Sequence>
        <Sequence from={4140} durationInFrames={420}>
          <S07DockScene layout={layout} />
        </Sequence>
        <Sequence from={4560} durationInFrames={420}>
          <S07ModulesGalleryScene layout={layout} />
        </Sequence>
        <Sequence from={4980} durationInFrames={420}>
          <S08FlyoutsScene layout={layout} />
        </Sequence>
        <Sequence from={5400} durationInFrames={360}>
          <S09FinaleScene layout={layout} />
        </Sequence>
      </GiliNativeHost>
    </AbsoluteFill>
  );
};
