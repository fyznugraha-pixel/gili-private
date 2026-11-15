import React from "react";
import { interpolate, useCurrentFrame } from "remotion";
import { EASE_GILI_IN_OUT } from "../../theme/timing";

export interface CursorKeyframe {
  frame: number;
  x: number;
  y: number;
  clickAtFrame?: number;
}

interface AnimatedCursorProps {
  keyframes: CursorKeyframe[];
  scale?: number;
  accentColor?: string;
}

export const AnimatedCursor: React.FC<AnimatedCursorProps> = ({
  keyframes,
  scale = 1.15,
  accentColor = "#38bdf8",
}) => {
  const frame = useCurrentFrame();
  if (keyframes.length === 0) return null;

  const frames = keyframes.map((k) => k.frame);
  const xs = keyframes.map((k) => k.x);
  const ys = keyframes.map((k) => k.y);

  const x =
    keyframes.length === 1
      ? xs[0]
      : interpolate(frame, frames, xs, {
          extrapolateLeft: "clamp",
          extrapolateRight: "clamp",
          easing: EASE_GILI_IN_OUT,
        });
  const y =
    keyframes.length === 1
      ? ys[0]
      : interpolate(frame, frames, ys, {
          extrapolateLeft: "clamp",
          extrapolateRight: "clamp",
          easing: EASE_GILI_IN_OUT,
        });

  let pressScale = 1;
  let rippleProgress = 0;

  for (const kf of keyframes) {
    if (kf.clickAtFrame == null) continue;
    const delta = frame - kf.clickAtFrame;
    if (delta >= 0 && delta <= 24) {
      if (delta <= 10) {
        pressScale = interpolate(delta, [0, 4, 10], [1, 0.84, 1], {
          extrapolateLeft: "clamp",
          extrapolateRight: "clamp",
        });
      }
      rippleProgress = interpolate(delta, [2, 24], [0.05, 1], {
        extrapolateLeft: "clamp",
        extrapolateRight: "clamp",
      });
    }
  }

  return (
    <div
      style={{
        position: "absolute",
        left: x,
        top: y,
        transform: `translate(-4px, -3px) scale(${scale * pressScale})`,
        transformOrigin: "4px 3px",
        pointerEvents: "none",
        zIndex: 90,
      }}
    >
      {rippleProgress > 0 && rippleProgress < 1 && (
        <div
          style={{
            position: "absolute",
            left: -14,
            top: -14,
            width: 34,
            height: 34,
            borderRadius: 9999,
            border: `2px solid ${accentColor}`,
            opacity: 1 - rippleProgress,
            transform: `scale(${0.4 + rippleProgress * 1.4})`,
          }}
        />
      )}

      <svg width="26" height="30" viewBox="0 0 26 30" fill="none">
        <path
          d="M3 2L3 24.5L9.2 18.8L13.8 27.5L17.4 25.6L12.8 16.9L21.5 16.4L3 2Z"
          fill="#ffffff"
          stroke="#0f172a"
          strokeWidth="2"
          strokeLinejoin="round"
        />
      </svg>
    </div>
  );
};
