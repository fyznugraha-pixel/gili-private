import React from "react";
import { AbsoluteFill, useCurrentFrame, useVideoConfig } from "remotion";
import { clampedInterpolate, giliSpring } from "../../theme/timing";

interface SceneTransitionProps {
  children: React.ReactNode;
  enterOffsetY?: number;
  delayFrames?: number;
  fadeInFrames?: number;
  fadeOutFrames?: number;
}

export const SceneTransition: React.FC<SceneTransitionProps> = ({
  children,
  enterOffsetY = 18,
  delayFrames = 0,
  fadeInFrames,
  fadeOutFrames,
}) => {
  const frame = useCurrentFrame();
  const { fps, durationInFrames } = useVideoConfig();
  const progress = giliSpring(frame, fps, "gentle", delayFrames);

  const enterOpacity =
    fadeInFrames && fadeInFrames > 0
      ? clampedInterpolate(frame, [delayFrames, delayFrames + fadeInFrames], [0, 1])
      : progress;

  const exitOpacity =
    fadeOutFrames && fadeOutFrames > 0 && durationInFrames > fadeOutFrames
      ? clampedInterpolate(frame, [durationInFrames - fadeOutFrames, durationInFrames], [1, 0])
      : 1;

  return (
    <AbsoluteFill
      style={{
        opacity: enterOpacity * exitOpacity,
        transform: `translateY(${(1 - progress) * enterOffsetY}px) scale(${0.985 + progress * 0.015})`,
      }}
    >
      {children}
    </AbsoluteFill>
  );
};
