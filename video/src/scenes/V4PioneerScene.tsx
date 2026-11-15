import React from "react";
import { AbsoluteFill, Sequence, useCurrentFrame } from "remotion";
import { clampedInterpolate } from "../theme/timing";
import { VideoLayoutMode } from "../theme/layoutPresets";
import { GiliWallpaper } from "../components/base/GiliWallpaper";
import { GiliNativeHost } from "../components/gili/GiliNativeHost";
import { S01HookScene } from "./pioneer/S01HookScene";
import { S02NotchScene } from "./pioneer/S02NotchScene";
import { S03MediaSysScene } from "./pioneer/S03MediaSysScene";
import { S04ShelfScene } from "./pioneer/S04ShelfScene";
import { S05ProductivityScene } from "./pioneer/S05ProductivityScene";
import { S07DockScene } from "./pioneer/S07DockScene";
import { S07ModulesGalleryScene } from "./pioneer/S07ModulesGalleryScene";
import { S08FlyoutsScene } from "./pioneer/S08FlyoutsScene";
import { S09FinaleScene } from "./pioneer/S09FinaleScene";
import { SfxCue, SoundtrackLayer } from "../audio/SoundtrackLayer";

export interface V4PioneerProps {
  layout?: VideoLayoutMode;
  withAudio?: boolean;
}

const V4_SFX_CUES: readonly SfxCue[] = [
  { id: "hook-drop", file: "audio/sfx-bass-drop.wav", frame: 108, volume: 0.78 },
  { id: "hook-notch-pop", file: "audio/sfx-spring-pop.wav", frame: 122, volume: 0.56 },

  { id: "s02-hover-tick", file: "audio/sfx-hover-tick.wav", frame: 262, volume: 0.72 },
  { id: "s02-expand-pop", file: "audio/sfx-spring-pop.wav", frame: 304, volume: 0.8 },
  { id: "s02-dnd-click", file: "audio/sfx-tile-click.wav", frame: 385, volume: 0.76 },
  { id: "s02-hotspot-click", file: "audio/sfx-tile-click.wav", frame: 460, volume: 0.76 },

  { id: "s03-media-tab", file: "audio/sfx-tile-click.wav", frame: 750, volume: 0.74 },
  { id: "s03-miniplayer-pop", file: "audio/sfx-spring-pop.wav", frame: 942, volume: 0.78 },

  { id: "s04-shelf-drop", file: "audio/sfx-dock-snap.wav", frame: 1172, volume: 0.82 },
  { id: "s04-qr-open", file: "audio/sfx-spring-pop.wav", frame: 1255, volume: 0.76 },
  { id: "s04-transfer-done", file: "audio/sfx-tile-click.wav", frame: 1425, volume: 0.76 },

  { id: "s05-todo-open", file: "audio/sfx-spring-pop.wav", frame: 1675, volume: 0.76 },
  { id: "s05-todo-check", file: "audio/sfx-tile-click.wav", frame: 1740, volume: 0.74 },
  { id: "s05-ai-open", file: "audio/sfx-spring-pop.wav", frame: 1815, volume: 0.78 },
  { id: "s05-sweep-dock", file: "audio/sfx-sweep-whoosh.wav", frame: 1922, volume: 0.72 },

  { id: "s06-dock-float", file: "audio/sfx-dock-snap.wav", frame: 2065, volume: 0.82 },
  { id: "s06-dock-autofit", file: "audio/sfx-tile-click.wav", frame: 2110, volume: 0.74 },
  { id: "s06-dock-liquid", file: "audio/sfx-tile-click.wav", frame: 2190, volume: 0.76 },
  { id: "s06-dock-resolve", file: "audio/sfx-spring-pop.wav", frame: 2290, volume: 0.68 },

  { id: "s07-tab-sistem", file: "audio/sfx-tile-click.wav", frame: 2495, volume: 0.74 },
  { id: "s07-tab-produktif", file: "audio/sfx-tile-click.wav", frame: 2570, volume: 0.74 },
  { id: "s07-dock-snap", file: "audio/sfx-dock-snap.wav", frame: 2650, volume: 0.82 },

  { id: "s08-flyout-start", file: "audio/sfx-tile-click.wav", frame: 2824, volume: 0.72 },
  { id: "s08-flyout-search", file: "audio/sfx-hover-tick.wav", frame: 2894, volume: 0.68 },
  { id: "s08-flyout-quick", file: "audio/sfx-tile-click.wav", frame: 2964, volume: 0.72 },
  { id: "s08-flyout-volume", file: "audio/sfx-hover-tick.wav", frame: 3034, volume: 0.68 },
  { id: "s08-flyout-cal", file: "audio/sfx-tile-click.wav", frame: 3104, volume: 0.72 },
  { id: "s08-flyout-tray", file: "audio/sfx-hover-tick.wav", frame: 3174, volume: 0.68 },

  { id: "s09-liquid-card", file: "audio/sfx-tile-click.wav", frame: 3288, volume: 0.76 },
  { id: "s09-finale-pop", file: "audio/sfx-spring-pop.wav", frame: 3416, volume: 0.8 },
];

export const V4PioneerScene: React.FC<V4PioneerProps> = ({
  layout = "9x16",
  withAudio = true,
}) => {
  const frame = useCurrentFrame();
  const s06Vibrant =
    clampedInterpolate(frame, [2180, 2220], [0, 1]) * clampedInterpolate(frame, [2368, 2398], [1, 0]);
  const s09Vibrant = clampedInterpolate(frame, [3224, 3266], [0, 1]);
  const vibrantMix = Math.max(s06Vibrant, s09Vibrant);

  return (
    <AbsoluteFill>
      <GiliWallpaper vibrantMix={vibrantMix} />
      {withAudio && <SoundtrackLayer cues={V4_SFX_CUES} />}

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
        <Sequence from={1530} durationInFrames={450}>
          <S05ProductivityScene layout={layout} />
        </Sequence>
        <Sequence from={1980} durationInFrames={420}>
          <S07DockScene layout={layout} />
        </Sequence>
        <Sequence from={2400} durationInFrames={420}>
          <S07ModulesGalleryScene layout={layout} />
        </Sequence>
        <Sequence from={2820} durationInFrames={420}>
          <S08FlyoutsScene layout={layout} />
        </Sequence>
        <Sequence from={3240} durationInFrames={360}>
          <S09FinaleScene layout={layout} />
        </Sequence>
      </GiliNativeHost>
    </AbsoluteFill>
  );
};
