import React from "react";
import { AbsoluteFill, useCurrentFrame, useVideoConfig } from "remotion";
import { giliSpring } from "../../theme/timing";

interface SceneTransitionProps {
  children: React.ReactNode;
  enterOffsetY?: number;
  delayFrames?: number;
}

export const SceneTransition: React.FC<SceneTransitionProps> = ({
  children,
  enterOffsetY = 18,
  delayFrames = 0,
}) => {
  const frame = useCurrentFrame();
  const { fps } = useVideoConfig();
  const progress = giliSpring(frame, fps, "gentle", delayFrames);

  return (
    <AbsoluteFill
      style={{
        opacity: progress,
        transform: `translateY(${(1 - progress) * enterOffsetY}px) scale(${0.985 + progress * 0.015})`,
      }}
    >
      {children}
    </AbsoluteFill>
  );
};
