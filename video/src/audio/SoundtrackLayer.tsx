import React from "react";
import { Audio } from "@remotion/media";
import { interpolate, staticFile, useCurrentFrame, useVideoConfig } from "remotion";

export interface SfxCue {
  id: string;
  file: string;
  frame: number;
  volume?: number;
}

interface BgmTrackProps {
  src: string;
  baseVolume: number;
  cues: readonly SfxCue[];
}

const BgmTrack: React.FC<BgmTrackProps> = ({ src, baseVolume, cues }) => {
  const frame = useCurrentFrame();
  const { durationInFrames } = useVideoConfig();

  const fadeIn = interpolate(frame, [0, 18], [0, 1], {
    extrapolateLeft: "clamp",
    extrapolateRight: "clamp",
  });
  const fadeOut = interpolate(
    frame,
    [Math.max(19, durationInFrames - 36), durationInFrames - 1],
    [1, 0],
    {
      extrapolateLeft: "clamp",
      extrapolateRight: "clamp",
    }
  );

  let duckFactor = 1;
  for (const cue of cues) {
    const delta = frame - cue.frame;
    if (delta >= -4 && delta <= 18) {
      const localDuck = interpolate(delta, [-4, 1, 18], [1, 0.66, 1], {
        extrapolateLeft: "clamp",
        extrapolateRight: "clamp",
      });
      duckFactor = Math.min(duckFactor, localDuck);
    }
  }

  return <Audio src={staticFile(src)} loop volume={baseVolume * fadeIn * fadeOut * duckFactor} />;
};

interface SoundtrackLayerProps {
  bgmFile?: string;
  bgmVolume?: number;
  cues: readonly SfxCue[];
}

export const SoundtrackLayer: React.FC<SoundtrackLayerProps> = ({
  bgmFile = "audio/bgm-gili-100bpm.wav",
  bgmVolume = 0.42,
  cues,
}) => {
  return (
    <>
      <BgmTrack src={bgmFile} baseVolume={bgmVolume} cues={cues} />
      {cues.map((cue) => (
        <Audio
          key={cue.id}
          from={cue.frame}
          src={staticFile(cue.file)}
          volume={cue.volume ?? 0.84}
        />
      ))}
    </>
  );
};
